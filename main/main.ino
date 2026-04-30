#include "esp32-hal.h"
#include "common.h"
#include <sys/unistd.h>
#include <esp_timer.h>

// ---- Pin assignments --------------------------------------------------------
#define SENSOR_HIGH_FORCE  GPIO_D0   // D0/GPIO0 – high-force channel
#define SENSOR_LOW_FORCE   GPIO_D1   // D1/GPIO1 – low-force channel
#define FEETECH_DATA_PIN   GPIO_D3   // D3/GPIO21 – servo bus DATA wire

// ---- Runtime mode -----------------------------------------------------------
// Both vars persist in RAM for the lifetime of the session (no EEPROM backing).
// masterMode:             true once the device has self-promoted to bus master.
// externalMasterDetected: latched true on first bus traffic seen in slave mode;
//                         prevents self-promotion until next reboot.
bool          masterMode             = false;
volatile bool externalMasterDetected = false;

// ---- Drivers (always compiled) ----------------------------------------------
#include "drivers/force_sensor/force_sensor.h"
#include "drivers/force_sensor/force_sensor.c"

// Uncomment to enable packet-level logging on USB serial.
// #define FEETECH_DEBUG

#include "drivers/feetech/feetech_responder.h"
#include "drivers/feetech/feetech_responder.c"
#include "drivers/feetech/feetech_master.h"
#include "drivers/feetech/feetech_master.c"
#include "system/bluetooth.h"
#include "system/bluetooth.c"

// ---- Virtual sensor register map (master mode) ------------------------------
// These values must stay in sync with feetech_responder.h so that the sensor
// appears identical to the host regardless of which mode is active.
#define SENSOR_BUS_ID        7      // bus ID the sensor uses in slave mode
#define SENSOR_REG_FORCE_L   0x38   // force low byte  (millinewtons)
#define SENSOR_REG_FORCE_H   0x39   // force high byte (millinewtons)
#define SENSOR_REG_MAP_SIZE  0x40

static uint8_t s_sensor_regs[SENSOR_REG_MAP_SIZE];
static uint8_t s_rx_pkt[512];
static uint8_t s_resp_buf[128];

static void sensor_regs_update(float force_n)
{
    uint32_t mn = (force_n >= 0.0f) ? (uint32_t)(force_n * 1000.0f + 0.5f) : 0;
    if (mn > 65535) mn = 65535;
    s_sensor_regs[SENSOR_REG_FORCE_L] = (uint8_t)(mn & 0xFF);
    s_sensor_regs[SENSOR_REG_FORCE_H] = (uint8_t)(mn >> 8);
}

static uint8_t build_response(uint8_t id, uint8_t error,
                               const uint8_t *data, uint8_t data_len,
                               uint8_t *out)
{
    uint8_t length = 2 + data_len;
    uint8_t sum    = id + length + error;
    for (uint8_t i = 0; i < data_len; i++) sum += data[i];
    uint8_t pos = 0;
    out[pos++] = 0xFF;
    out[pos++] = 0xFF;
    out[pos++] = id;
    out[pos++] = length;
    out[pos++] = error;
    for (uint8_t i = 0; i < data_len; i++) out[pos++] = data[i];
    out[pos++] = ~sum;
    return pos;
}

static void handle_sensor_packet(const uint8_t *pkt, uint8_t pkt_len)
{
    if (pkt_len < 6) return;
    uint8_t inst = pkt[4];
    if (inst == 0x01) {   // PING
        uint8_t n = build_response(SENSOR_BUS_ID, 0, NULL, 0, s_resp_buf);
        bluetooth_send(s_resp_buf, n);
    } else if (inst == 0x02 && pkt_len >= 8) {   // READ
        uint8_t reg      = pkt[5];
        uint8_t read_len = pkt[6];
        if ((uint16_t)reg + read_len > SENSOR_REG_MAP_SIZE) {
            uint8_t n = build_response(SENSOR_BUS_ID, 0x04, NULL, 0, s_resp_buf);
            bluetooth_send(s_resp_buf, n);
            return;
        }
        uint8_t n = build_response(SENSOR_BUS_ID, 0,
                                   &s_sensor_regs[reg], read_len, s_resp_buf);
        bluetooth_send(s_resp_buf, n);
    }
    // WRITE: silently ignored – sensor registers are read-only
}

// ---- Auto-master-mode timer -------------------------------------------------
// Fires every 250 ms. The callback only sets a flag; ADC reads and mode init
// happen in loop() on the main task to avoid cross-task API issues.

static esp_timer_handle_t s_mode_timer = NULL;
static volatile bool      s_check_mode = false;

static void mode_timer_cb(void *arg)
{
    if (!externalMasterDetected)
        s_check_mode = true;
}

// ==========================================================================

void setup()
{
    Serial.begin(115200);
    delay(2000);
    Serial.println("[setup] start");

    pinMode(GPIO_LED_BLUE, OUTPUT);
    digitalWrite(GPIO_LED_BLUE, HIGH);   // off (active-low)
    Serial.println("[setup] LED ok");

    force_sensor_init(SENSOR_HIGH_FORCE, SENSOR_LOW_FORCE);
    Serial.println("[setup] force sensor ok");

    feetech_responder_init(FEETECH_DATA_PIN);
    Serial.println("[setup] responder ok");

    esp_timer_create_args_t ta = {};
    ta.callback = mode_timer_cb;
    ta.name     = "mode_chk";
    esp_err_t err = esp_timer_create(&ta, &s_mode_timer);
    if (err != ESP_OK) {
        Serial.printf("[setup] timer create FAILED: %d\n", err);
        return;
    }
    err = esp_timer_start_periodic(s_mode_timer, 250 * 1000ULL);
    if (err != ESP_OK) {
        Serial.printf("[setup] timer start FAILED: %d\n", err);
        return;
    }
    Serial.println("[setup] timer ok – entering loop");
}

void loop()
{
    // Rate-limited heartbeat so we know loop() is alive.
    static uint32_t last_hb_ms = 0;
    uint32_t hb_now = millis();
    if (hb_now - last_hb_ms >= 1000) {
        last_hb_ms = hb_now;
        Serial.printf("[loop] alive master=%d chk=%d ext=%d\n",
                      (int)masterMode, (int)s_check_mode, (int)externalMasterDetected);
    }

    // Master-mode transition: armed by timer, executed here to keep analogRead
    // and init calls on the main Arduino task.
    // Poll the bus before the blocking ADC reads so any pending PING/READ is
    // answered before we stall – analogRead can take 4–10 ms and the Feetech
    // master's response window is only 5 ms.
    if (s_check_mode && !masterMode) {
        s_check_mode = false;
        feetech_responder_poll();                      // drain before blocking
        int adc_high = analogRead(SENSOR_HIGH_FORCE);
        int adc_low  = analogRead(SENSOR_LOW_FORCE);
        feetech_responder_poll();                      // drain anything that arrived during ADC

        if (adc_high > 1000 && adc_low > 1000) {
            Serial.println("[mode] -> activating master + BT");
            esp_timer_stop(s_mode_timer);
            esp_timer_delete(s_mode_timer);
            s_mode_timer = NULL;
            masterMode = true;
            feetech_master_init(FEETECH_DATA_PIN);
            bluetooth_init("soarm-robonine");
        }
    }

    if (masterMode) {
        // ---- Master: Bluetooth bridge ----------------------------------------
        static uint32_t last_sensor_ms = 0;
        static uint32_t led_change_ms  = 0;
        static bool     led_on         = false;
        uint32_t now = millis();

        if (now - last_sensor_ms >= 50) {
            last_sensor_ms = now;
            sensor_regs_update(force_sensor_read());
        }

        // Blink blue LED: 100 ms on, 1000 ms off.
        uint32_t led_interval = led_on ? 50 : 1000;
        if (now - led_change_ms >= led_interval) {
            led_on = !led_on;
            digitalWrite(GPIO_LED_BLUE, led_on ? LOW : HIGH);
            led_change_ms = now;
        }

        size_t rx_len = bluetooth_recv(s_rx_pkt, sizeof(s_rx_pkt));
        if (rx_len < 6) return;
        if (s_rx_pkt[0] != 0xFF || s_rx_pkt[1] != 0xFF) return;

        uint8_t id = s_rx_pkt[2];
#ifdef FEETECH_DEBUG
        uint8_t inst = s_rx_pkt[4];
        if (inst == 0x02 && rx_len >= 8)
            Serial.printf("[bt  RX] id=%02X READ reg=%02X n=%u\n", id, s_rx_pkt[5], s_rx_pkt[6]);
        else if (id == 0xFE) {
            Serial.printf("[bt  RX] BROADCAST WRITE len=%u:", (unsigned)rx_len);
            for (size_t _i = 0; _i < rx_len; _i++) Serial.printf(" %02X", s_rx_pkt[_i]);
            Serial.printf("\n");
        } else
            Serial.printf("[bt  RX] id=%02X inst=%02X len=%u\n", id, inst, (unsigned)rx_len);
#endif

        if (id == SENSOR_BUS_ID) {
            // Sensor request: serve locally, never touch the physical bus.
            handle_sensor_packet(s_rx_pkt, (uint8_t)rx_len);
        } else if (id == 0xFE) {
            // Broadcast (e.g. SYNC_WRITE): forward to bus, no response expected.
            feetech_master_send(s_rx_pkt, (uint8_t)rx_len);
        } else {
            // Motor packet: forward to bus and relay the response back to host.
            uint8_t n = feetech_master_transact(s_rx_pkt, (uint8_t)rx_len,
                                                s_resp_buf, sizeof(s_resp_buf));
#ifdef FEETECH_DEBUG
            if (n == 0) Serial.printf("[bt  TX] id=%02X no response to forward\n", id);
            else         Serial.printf("[bt  TX] id=%02X forwarding %u bytes\n", id, n);
#endif
            if (n > 0) bluetooth_send(s_resp_buf, n);
        }

    } else {
        // ---- Slave: sit on bus as ID 7, serve force-sensor data --------------
        static uint32_t last_read_ms = 0;
        uint32_t now = millis();
        if (now - last_read_ms >= 50) {   // ~20 Hz
            last_read_ms = now;
            feetech_responder_update(force_sensor_read());
        }
        feetech_responder_poll();
    }
}
