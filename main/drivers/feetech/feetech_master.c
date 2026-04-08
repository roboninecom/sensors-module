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

// GPIO matrix signal indices (ESP32-S3).
#ifndef U1TXD_OUT_IDX
#  define U1TXD_OUT_IDX    15
#endif
#ifndef SIG_GPIO_OUT_IDX
#  define SIG_GPIO_OUT_IDX 256
#endif

#define SERVO_BAUD        1000000
#define SERVO_TIMEOUT_MS  5

static HardwareSerial *s_serial   = &Serial1;
static int             s_data_pin = -1;

// ---------------------------------------------------------------------------
// TX direction control
// ---------------------------------------------------------------------------

static void tx_enable(void)
{
    // Step 1: re-enable the output buffer (func_sel still routes GPIO.out=HIGH,
    // so the line stays HIGH while we switch sources – no glitch).
    if (s_data_pin < 32)
        GPIO.enable_w1ts = (1UL << s_data_pin);
    else
        GPIO.enable1_w1ts.data = (1UL << (s_data_pin - 32));
    // Step 2: connect UART1 TX signal to the pad.
    GPIO.func_out_sel_cfg[s_data_pin].func_sel = U1TXD_OUT_IDX;
}

static void tx_disable(void)
{
    // Step 1: detach UART TX – pad now routes GPIO.out (HIGH) instead.
    GPIO.func_out_sel_cfg[s_data_pin].func_sel = SIG_GPIO_OUT_IDX;
    // Step 2: disable the output buffer → pad is truly high-Z.
    if (s_data_pin < 32)
        GPIO.enable_w1tc = (1UL << s_data_pin);
    else
        GPIO.enable1_w1tc.data = (1UL << (s_data_pin - 32));
}

// Drain exactly n bytes from the RX buffer (our own TX echo).
static void discard_echo(uint8_t n)
{
    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;
    uint8_t  done = 0;
    while (done < n && millis() < deadline) {
        if (s_serial->available()) { s_serial->read(); done++; }
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void feetech_master_init(int data_pin)
{
    s_data_pin = (int)digitalPinToGPIONumber(data_pin);
    s_serial->begin(SERVO_BAUD, SERIAL_8N1, data_pin /*rx*/, data_pin /*tx*/);

    // Pre-set GPIO output register HIGH so tx_enable() step 1 does not glitch.
    if (s_data_pin < 32)
        GPIO.out_w1ts = (1UL << s_data_pin);
    else
        GPIO.out1_w1ts.data = (1UL << (s_data_pin - 32));

    tx_disable();   // start high-Z; motors may drive the bus immediately
}

uint8_t feetech_master_transact(const uint8_t *pkt, uint8_t pkt_len,
                                uint8_t *resp_buf, uint8_t resp_max)
{
    tx_enable();
    s_serial->write(pkt, pkt_len);
    s_serial->flush();        // wait for last stop bit
    discard_echo(pkt_len);    // clear loopback echo from RX buffer
    tx_disable();             // release bus; motor can now respond

    uint32_t deadline = millis() + SERVO_TIMEOUT_MS;
    uint8_t  n = 0;
    while (n < resp_max && millis() < deadline) {
        if (s_serial->available()) resp_buf[n++] = s_serial->read();
    }
    return n;
}

void feetech_master_send(const uint8_t *pkt, uint8_t pkt_len)
{
    tx_enable();
    s_serial->write(pkt, pkt_len);
    s_serial->flush();
    discard_echo(pkt_len);
    tx_disable();
}
