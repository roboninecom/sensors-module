#include "esp32-hal.h"
#include "common.h"
#include <sys/unistd.h>

// ---- Mode select --------------------------------------------------------
// Leave commented for slave mode: sit on the bus as ID 7 and serve
// force-sensor data to an upstream controller.
// Uncomment for master mode: become the sole bus master and expose both
// motors and the sensor transparently over Bluetooth.
#define MASTER_MODE

// ---- Drivers ------------------------------------------------------------
#include "drivers/force_sensor/force_sensor.h"
#include "drivers/force_sensor/force_sensor.c"

#ifdef MASTER_MODE
// #  define FEETECH_DEBUG
#  include "drivers/feetech/feetech_master.h"
#  include "drivers/feetech/feetech_master.c"
#  include "system/bluetooth.h"
#  include "system/bluetooth.c"
#else
// Enable packet-level logging on USB serial (slave mode only).
#  define FEETECH_DEBUG
// Uncomment to suppress sensor TX and test bus-conflict behavior.
// #  define FEETECH_TX_SILENT
#  include "drivers/feetech/feetech_responder.h"
#  include "drivers/feetech/feetech_responder.c"
#endif

// ---- Pin assignments ----------------------------------------------------
#define SENSOR_HIGH_FORCE  GPIO_D0   // D0/GPIO0 – high-force channel
#define SENSOR_LOW_FORCE   GPIO_D1   // D1/GPIO1 – low-force channel
#define FEETECH_DATA_PIN   GPIO_D3   // D3/GPIO21 – servo bus DATA wire

// ==========================================================================
// MASTER MODE – Bluetooth bridge
// ==========================================================================
#ifdef MASTER_MODE

// Bus ID and register map for the local force sensor.
// These values must stay in sync with feetech_responder.h so that the sensor
// appears identical to the host regardless of which mode is active.
#define SENSOR_BUS_ID        7      // bus ID the sensor uses in slave mode
#define SENSOR_REG_FORCE_L   0x38   // force low byte  (millinewtons)
#define SENSOR_REG_FORCE_H   0x39   // force high byte (millinewtons)
#define SENSOR_REG_MAP_SIZE  0x40

static uint8_t s_sensor_regs[SENSOR_REG_MAP_SIZE];
static uint8_t s_rx_pkt[512];
static uint8_t s_resp_buf[128];

// Push a fresh force reading into the virtual sensor register map.
static void sensor_regs_update(float force_n)
{
    uint32_t mn = (force_n >= 0.0f) ? (uint32_t)(force_n * 1000.0f + 0.5f) : 0;
    if (mn > 65535) mn = 65535;
    s_sensor_regs[SENSOR_REG_FORCE_L] = (uint8_t)(mn & 0xFF);
    s_sensor_regs[SENSOR_REG_FORCE_H] = (uint8_t)(mn >> 8);
}

// Build a Feetech status response into out[]; return total byte count.
static uint8_t build_response(uint8_t id, uint8_t error,
                               const uint8_t *data, uint8_t data_len,
                               uint8_t *out)
{
    uint8_t length = 2 + data_len;   // error + data + checksum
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

// Respond over BT to a packet targeting our local sensor (SENSOR_BUS_ID).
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

void setup()
{
    Serial.begin(115200);
    delay(2000);
    force_sensor_init(SENSOR_HIGH_FORCE, SENSOR_LOW_FORCE);
    feetech_master_init(FEETECH_DATA_PIN);
    bluetooth_init("soarm-robonine");
}

void loop()
{
    static uint32_t last_sensor_ms = 0;
    uint32_t now = millis();

    // Refresh sensor registers ~20 Hz, independent of BT traffic.
    if (now - last_sensor_ms >= 50) {
        last_sensor_ms = now;
        sensor_regs_update(force_sensor_read());
    }

    // Process one incoming BT packet per iteration.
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
        // Motor packet: forward to bus and relay the response back to the host.
        uint8_t n = feetech_master_transact(s_rx_pkt, (uint8_t)rx_len,
                                             s_resp_buf, sizeof(s_resp_buf));
#ifdef FEETECH_DEBUG
        if (n == 0) Serial.printf("[bt  TX] id=%02X no response to forward\n", id);
        else         Serial.printf("[bt  TX] id=%02X forwarding %u bytes\n", id, n);
#endif
        if (n > 0) bluetooth_send(s_resp_buf, n);
    }
}

// ==========================================================================
// SLAVE MODE – sit on bus as ID 7, serve force-sensor data
// ==========================================================================
#else

void setup()
{
    Serial.begin(115200);
    force_sensor_init(SENSOR_HIGH_FORCE, SENSOR_LOW_FORCE);
    feetech_responder_init(FEETECH_DATA_PIN);
}

void loop()
{
    static uint32_t last_read_ms = 0;
    uint32_t now = millis();
    if (now - last_read_ms >= 50) {   // ~20 Hz
        last_read_ms = now;
        float force_n = force_sensor_read();
        feetech_responder_update(force_n);
        // Serial.printf("%.3f\n", force_n);
    }
    feetech_responder_poll();
}

#endif  // MASTER_MODE
