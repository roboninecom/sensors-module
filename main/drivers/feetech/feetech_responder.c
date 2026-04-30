// Feetech STS3215-compatible slave responder – half-duplex UART, no dir pin.
//
// Packet format:  0xFF 0xFF | ID | LEN | INST | [PARAMS...] | CHECKSUM
// Checksum:       ~(ID + LEN + INST + PARAMS...)
// Status reply:   0xFF 0xFF | ID | LEN | ERR  | [DATA...]   | CHECKSUM
//
// Half-duplex TX gating
// ---------------------
// A standard ESP32 UART TX always drives the GPIO (push-pull HIGH when idle).
// On a shared single-wire bus this permanently fights every LOW that a motor
// drives for a start bit, corrupting all motor responses.
//
// Correct approach: two-step disable mirroring ESP-IDF gpio_output_disable().
//
//   tx_disable():
//     1. Switch func_sel to SIG_GPIO_OUT_IDX – detach UART TX signal from pad.
//     2. Clear GPIO.enable – disable the pad output buffer → truly high-Z.
//   tx_enable():
//     1. Set GPIO.enable – enable the output buffer (still routing GPIO.out=HIGH,
//        so the line stays HIGH while we switch signal sources).
//     2. Switch func_sel to U1TXD_OUT_IDX – UART TX now drives the pad.
//
// With oen_sel=0 (default), OE for SIG_GPIO_OUT_IDX comes from GPIO.enable.
// Both steps are necessary: func_sel alone leaves OE controlled by the UART
// peripheral (always 1); GPIO.enable alone has no effect because oen_sel=0 means
// the peripheral (UART, OE=1) still overrides it.
//
// Transmitted bytes are echoed back on the shared DATA line; the driver
// discards its own echo after every response.
//
// Debug logging
// -------------
// Define FEETECH_DEBUG to enable packet-level logging on Serial (USB).
// Every packet seen on the bus is printed with its ID and instruction.
// When the sensor responds, the outgoing packet is also logged.
// Disable for production to avoid blocking the loop with Serial I/O.

// #define FEETECH_DEBUG

// Define FEETECH_TX_SILENT to completely suppress all sensor responses.
// Use this to isolate whether the idle TX state (not the response TX) is
// corrupting the bus.  Motors should become visible with this defined.
// #define FEETECH_TX_SILENT

#include "feetech_responder.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <driver/uart.h>
#include <soc/gpio_struct.h>
#include <soc/gpio_sig_map.h>
#include <string.h>

// GPIO matrix signal indices – values come from <soc/gpio_sig_map.h>.
// U1TXD_OUT_IDX routes UART1 TX to a pad.
// SIG_GPIO_OUT_IDX detaches any peripheral and routes the GPIO output register.
// Fallbacks below are verified correct for ESP32-C3 and ESP32-C6 (both use 9 / 128).
#ifndef U1TXD_OUT_IDX
#  define U1TXD_OUT_IDX     9    // ESP32-C3/C6: confirmed in soc/gpio_sig_map.h
#endif
#ifndef SIG_GPIO_OUT_IDX
#  define SIG_GPIO_OUT_IDX 128   // ESP32-C3/C6: confirmed in soc/gpio_sig_map.h
#endif

#define SERVO_BAUD        1000000
#define SERVO_TIMEOUT_MS  5

#define INST_PING   0x01
#define INST_READ   0x02
#define INST_WRITE  0x03

#define REG_MAP_SIZE  0x40   // covers 0x00..0x3F (includes 0x38/0x39)

static HardwareSerial *s_serial = &Serial1;
static uint8_t s_regs[REG_MAP_SIZE];
static int s_data_pin = -1;

extern volatile bool externalMasterDetected;

// ---------------------------------------------------------------------------
// TX direction control – enable only while actively transmitting
// ---------------------------------------------------------------------------

static void tx_enable(void)
{
    // Step 1: re-enable the output buffer (out_sel is still SIG_GPIO_OUT_IDX so
    // the pad briefly drives HIGH from GPIO.out – same level as bus idle, no glitch).
    GPIO.enable_w1ts.val = (1UL << s_data_pin);
    // Step 2: connect UART1 TX signal to the pad.
    GPIO.func_out_sel_cfg[s_data_pin].out_sel = U1TXD_OUT_IDX;
}

static void tx_disable(void)
{
    // Step 1: detach UART TX – pad now routes GPIO.out (HIGH) instead.
    GPIO.func_out_sel_cfg[s_data_pin].out_sel = SIG_GPIO_OUT_IDX;
    // Step 2: disable the output buffer → pad is truly high-Z.
    // With oen_sel=0 and out_sel=SIG_GPIO_OUT_IDX, OE source is GPIO.enable.
    GPIO.enable_w1tc.val = (1UL << s_data_pin);
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Drain exactly n bytes from the RX buffer (our own TX echo).
static void discard_echo(uint8_t n)
{
    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;
    uint8_t done = 0;
    while (done < n && millis() < deadline) {
        if (s_serial->available()) { s_serial->read(); done++; }
    }
}

// ---------------------------------------------------------------------------
// Debug helpers
// ---------------------------------------------------------------------------

#ifdef FEETECH_DEBUG
static void debug_dump_pkt(const char *label, uint8_t id, uint8_t length,
                            const uint8_t *body)
{
    Serial.printf("[feetech] %s id=%02X len=%u inst=%02X", label, id, length, body[0]);
    for (uint8_t i = 1; i < length - 1; i++) {
        Serial.printf(" %02X", body[i]);
    }
    Serial.printf(" cs=%02X\n", body[length - 1]);
}
#endif

// ---------------------------------------------------------------------------

// Send a status response packet (error=0 for success).
static void slave_respond(uint8_t error, const uint8_t *data, uint8_t data_len)
{
    uint8_t length = 2 + data_len;   // error + data + checksum
    uint8_t sum    = FEETECH_SLAVE_ID + length + error;
    for (uint8_t i = 0; i < data_len; i++) sum += data[i];

    uint8_t pkt[REG_MAP_SIZE + 6];
    uint8_t pos = 0;
    pkt[pos++] = 0xFF;
    pkt[pos++] = 0xFF;
    pkt[pos++] = FEETECH_SLAVE_ID;
    pkt[pos++] = length;
    pkt[pos++] = error;
    for (uint8_t i = 0; i < data_len; i++) pkt[pos++] = data[i];
    pkt[pos++] = ~sum;

#ifdef FEETECH_TX_SILENT
    return;   // TX suppressed – sensor never drives the bus; motors should be visible
#endif
#ifdef FEETECH_DEBUG
    Serial.printf("[feetech] TX err=%02X data_len=%u:", error, data_len);
    for (uint8_t i = 0; i < data_len; i++) Serial.printf(" %02X", data[i]);
    Serial.printf("\n");
#endif
    tx_enable();
    s_serial->write(pkt, pos);
    s_serial->flush();      // wait for last stop bit
    tx_disable();           // release bus before draining echo (same reason as master driver)
    discard_echo(pos);      // echo bytes already in RX FIFO from same-pin loopback
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void feetech_responder_init(int data_pin)
{
    // data_pin is an Arduino logical pin number; convert to raw GPIO for register ops.
    s_data_pin = (int)digitalPinToGPIONumber(data_pin);
    memset(s_regs, 0, sizeof(s_regs));

    // Identity registers – explicitly zero (no EEPROM identity data on this device).
    s_regs[FEETECH_REG_FIRMWARE_MAJOR] = 0x00;
    s_regs[FEETECH_REG_FIRMWARE_MINOR] = 0x00;
    s_regs[FEETECH_REG_SERVO_SERIES]   = 0x00;
    s_regs[FEETECH_REG_MODEL_L]        = 0x00;
    s_regs[FEETECH_REG_MODEL_H]        = 0x00;

    // Init UART1 RX on data_pin. TX is intentionally -1 here: passing the same
    // GPIO as both rxPin and txPin hangs inside uart_set_pin() on ESP32-C6 in
    // arduino-esp32 3.x. The TX hardware path is initialised separately below.
    s_serial->begin(SERVO_BAUD, SERIAL_8N1, data_pin /*rx*/, -1 /*tx: see below*/);

    // Route UART1 TX to data_pin via ESP-IDF. begin() with txPin=-1 leaves the
    // TX GPIO matrix entry unconfigured on some builds, so write()+flush() silently
    // transmit to nowhere. uart_set_pin() properly wires up U1TXD → data_pin.
    uart_set_pin(UART_NUM_1, data_pin, UART_PIN_NO_CHANGE,
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    // Pre-load GPIO output register HIGH so tx_enable() step 1 doesn't glitch low.
    GPIO.out_w1ts.val = (1UL << s_data_pin);

    // Start with TX disconnected and output buffer disabled → pad is high-Z.
    // Motors can now drive the bus freely.
    tx_disable();

    Serial.printf("[feetech] init gpio=%d U1TXD=%d SIG_OUT=%d out_sel=%lu en=%d\n",
                  s_data_pin, U1TXD_OUT_IDX, SIG_GPIO_OUT_IDX,
                  (unsigned long)GPIO.func_out_sel_cfg[s_data_pin].out_sel,
                  (int)((GPIO.enable.val >> s_data_pin) & 1));
}

void feetech_responder_update(float force_n)
{
    uint32_t mn = (force_n >= 0.0f) ? (uint32_t)(force_n * 1000.0f + 0.5f) : 0;
    if (mn > 65535) mn = 65535;
    s_regs[FEETECH_REG_POSITION_L] = (uint8_t)(mn & 0xFF);
    s_regs[FEETECH_REG_POSITION_H] = (uint8_t)(mn >> 8);
}

void feetech_responder_poll(void)
{
    if (!s_serial->available()) return;

    // Sync to the two-byte header 0xFF 0xFF.
    if (s_serial->peek() != 0xFF) { s_serial->read(); return; }
    s_serial->read();   // consume first 0xFF

    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;

    while (!s_serial->available() && millis() < deadline);
    if (!s_serial->available() || s_serial->peek() != 0xFF) return;
    s_serial->read();   // consume second 0xFF

    // Read ID and LEN.
    while (!s_serial->available() && millis() < deadline);
    if (!s_serial->available()) return;
    uint8_t id = s_serial->read();

    while (!s_serial->available() && millis() < deadline);
    if (!s_serial->available()) return;
    uint8_t length = s_serial->read();   // inst + params + checksum

    // Read body (instruction + params + checksum = length bytes).
    uint8_t body[32];
    if (length > sizeof(body)) return;

    uint8_t n = 0;
    while (n < length && millis() < deadline) {
        if (s_serial->available()) body[n++] = s_serial->read();
    }
    if (n < length) return;

    // Only respond to packets addressed to us.
    if (id != FEETECH_SLAVE_ID) return;

    // Verify checksum: ~(id + length + body[0..length-2]) == body[length-1]
    uint8_t sum = id + length;
    for (uint8_t i = 0; i < length - 1; i++) sum += body[i];
    if ((uint8_t)(~sum) != body[length - 1]) {
#ifdef FEETECH_DEBUG
        Serial.printf("[feetech] RX id=%02X – BAD CHECKSUM (got %02X want %02X)\n", id, body[length - 1], (uint8_t)(~sum));
#endif
        return;
    }

    // Checksum-verified packet: a real master is on the bus.
    externalMasterDetected = true;

#ifdef FEETECH_DEBUG
    debug_dump_pkt(id == FEETECH_SLAVE_ID ? "RX ours" : "RX other",
                   id, length, body);
#endif

    uint8_t inst = body[0];

    if (inst == INST_PING) {
        slave_respond(0, NULL, 0);
    } else if (inst == INST_READ && length >= 4) {
        uint8_t reg      = body[1];
        uint8_t read_len = body[2];
        if ((uint16_t)reg + read_len > REG_MAP_SIZE) {
            slave_respond(0x04, NULL, 0);   // range error
            return;
        }
        slave_respond(0, &s_regs[reg], read_len);
    }
    // WRITE ignored – this device exposes read-only sensor data.
}
