// Feetech STS3215-compatible slave responder – half-duplex UART, no dir pin.
//
// Packet format:  0xFF 0xFF | ID | LEN | INST | [PARAMS...] | CHECKSUM
// Checksum:       ~(ID + LEN + INST + PARAMS...)
// Status reply:   0xFF 0xFF | ID | LEN | ERR  | [DATA...]   | CHECKSUM
//
// Transmitted bytes are echoed back on the shared DATA line; the driver
// discards its own echo after every response.

#include "feetech_responder.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <string.h>

#define SERVO_BAUD        1000000
#define SERVO_TIMEOUT_MS  5

#define INST_PING   0x01
#define INST_READ   0x02
#define INST_WRITE  0x03

#define REG_MAP_SIZE  0x40   // covers 0x00..0x3F (includes 0x38/0x39)

static HardwareSerial *s_serial = &Serial1;
static uint8_t s_regs[REG_MAP_SIZE];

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

    s_serial->write(pkt, pos);
    s_serial->flush();        // wait for last stop bit before reading echo
    discard_echo(pos);        // remove loopback echo from RX buffer
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void feetech_responder_init(int data_pin)
{
    memset(s_regs, 0, sizeof(s_regs));

    // Identity registers – explicitly zero (no EEPROM data on this device).
    s_regs[FEETECH_REG_FIRMWARE_MAJOR] = 0x00;
    s_regs[FEETECH_REG_FIRMWARE_MINOR] = 0x00;
    s_regs[FEETECH_REG_SERVO_SERIES]   = 0x00;
    s_regs[FEETECH_REG_MODEL_L]        = 0x00;
    s_regs[FEETECH_REG_MODEL_H]        = 0x00;

    // Same GPIO for TX and RX – standard half-duplex wiring on the bus.
    s_serial->begin(SERVO_BAUD, SERIAL_8N1, data_pin /*rx*/, data_pin /*tx*/);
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
    if ((uint8_t)(~sum) != body[length - 1]) return;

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
