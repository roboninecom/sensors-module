#pragma once

#include <stdint.h>

// Feetech bus master – half-duplex UART, no direction pin (GPIO-matrix TX gating).
//
// Wiring: single DATA wire connected to the ESP32 UART pin; no external
// line driver or direction-control pin is required.
//
// This device is the sole master on the bus.  Motors are addressed by IDs
// 1–6.  The force sensor (ID 7) is handled locally in main.ino and never
// reaches the physical bus.

// Maximum bytes read from one servo status response.
#define FEETECH_MASTER_RESP_MAX  32

// Initialize UART1 for half-duplex master communication.
// data_pin: Arduino logical pin wired to the servo bus DATA line.
// Call once during setup().
void feetech_master_init(int data_pin);

// Send pkt to the bus, then read the servo's status response into resp_buf.
// Returns the number of bytes written into resp_buf (0 on timeout/error).
// Use for unicast packets only; for broadcast use feetech_master_send().
uint8_t feetech_master_transact(const uint8_t *pkt, uint8_t pkt_len,
                                uint8_t *resp_buf, uint8_t resp_max);

// Send pkt to the bus without waiting for a response.
// Use for broadcast (ID=0xFE) and SYNC_WRITE packets.
void feetech_master_send(const uint8_t *pkt, uint8_t pkt_len);
