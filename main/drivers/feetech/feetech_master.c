// Feetech bus master – half-duplex UART, no direction pin.
//
// TX gating uses the same two-step GPIO-matrix approach as feetech_responder:
//   tx_enable():  re-enable output buffer, then route U1TXD to the pad.
//   tx_disable(): detach U1TXD from the pad, then disable output buffer → high-Z.
// This keeps the pad at high-Z during RX so motors can drive the bus freely.

#include "feetech_master.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <soc/gpio_struct.h>
#include <soc/gpio_sig_map.h>

// GPIO matrix signal indices, verified correct for ESP32-C3 and ESP32-C6.
#ifndef U1TXD_OUT_IDX
#  define U1TXD_OUT_IDX     9
#endif
#ifndef SIG_GPIO_OUT_IDX
#  define SIG_GPIO_OUT_IDX 128
#endif

#ifndef SERVO_BAUD
#  define SERVO_BAUD        1000000
#endif
#ifndef SERVO_TIMEOUT_MS
#  define SERVO_TIMEOUT_MS  5
#endif

static HardwareSerial *fm_serial   = &Serial1;
static int             fm_data_pin = -1;

// ---------------------------------------------------------------------------
// TX direction control
// ---------------------------------------------------------------------------

static void fm_tx_enable(void)
{
    // Step 1: re-enable the output buffer (out_sel still routes GPIO.out=HIGH,
    // so the line stays HIGH while we switch sources – no glitch).
    GPIO.enable_w1ts.val = (1UL << fm_data_pin);
    // Step 2: connect UART1 TX signal to the pad.
    GPIO.func_out_sel_cfg[fm_data_pin].out_sel = U1TXD_OUT_IDX;
}

static void fm_tx_disable(void)
{
    // Step 1: detach UART TX – pad now routes GPIO.out (HIGH) instead.
    GPIO.func_out_sel_cfg[fm_data_pin].out_sel = SIG_GPIO_OUT_IDX;
    // Step 2: disable the output buffer → pad is truly high-Z.
    GPIO.enable_w1tc.val = (1UL << fm_data_pin);
}

// Drain exactly n bytes from the RX buffer (our own TX echo).
static void fm_discard_echo(uint8_t n)
{
    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;
    uint8_t  done = 0;
    while (done < n && millis() < deadline) {
        if (fm_serial->available()) { fm_serial->read(); done++; }
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void feetech_master_init(int data_pin)
{
    fm_data_pin = (int)digitalPinToGPIONumber(data_pin);
    fm_serial->begin(SERVO_BAUD, SERIAL_8N1, data_pin /*rx*/, -1 /*tx: manual via GPIO matrix*/);

    // Pre-set GPIO output register HIGH so fm_tx_enable() step 1 does not glitch.
    GPIO.out_w1ts.val = (1UL << fm_data_pin);

    fm_tx_disable();   // start high-Z; motors may drive the bus immediately
}

uint8_t feetech_master_transact(const uint8_t *pkt, uint8_t pkt_len,
                                uint8_t *resp_buf, uint8_t resp_max)
{
#ifdef FEETECH_DEBUG
    Serial.printf("[bus TX] id=%02X inst=%02X len=%u\n", pkt[2], pkt[4], pkt_len);
#endif
    fm_tx_enable();
    fm_serial->write(pkt, pkt_len);
    fm_serial->flush();           // wait for last stop bit
    fm_tx_disable();              // release bus BEFORE draining echo – echo bytes are
    fm_discard_echo(pkt_len);     // already in the RX FIFO (same-pin loopback), so
                                  // releasing first lets a fast-responding servo drive
                                  // the bus without fighting our idle-HIGH output

    // Response format: FF FF ID LEN ERR [data...] CHK — total = 4 + LEN bytes.
    // Once 4 bytes are in hand the expected packet size is known; bail early
    // instead of always burning the full SERVO_TIMEOUT_MS window.
    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;
    uint8_t  n        = 0;
    uint8_t  expected = resp_max;
    while (n < expected && millis() < deadline) {
        if (fm_serial->available()) {
            resp_buf[n++] = fm_serial->read();
            if (n == 4 && resp_buf[0] == 0xFF && resp_buf[1] == 0xFF) {
                uint8_t total = 4 + resp_buf[3];
                if (total < resp_max) expected = total;
            }
        }
    }
#ifdef FEETECH_DEBUG
    if (n == 0) {
        Serial.printf("[bus RX] id=%02X TIMEOUT\n", pkt[2]);
    } else {
        Serial.printf("[bus RX] id=%02X n=%u:", pkt[2], n);
        for (uint8_t i = 0; i < n; i++) Serial.printf(" %02X", resp_buf[i]);
        Serial.printf("\n");
    }
#endif
    return n;
}

void feetech_master_send(const uint8_t *pkt, uint8_t pkt_len)
{
    fm_tx_enable();
    fm_serial->write(pkt, pkt_len);
    fm_serial->flush();
    fm_tx_disable();           // release bus before draining echo (same reason as transact)
    fm_discard_echo(pkt_len);
}
