#pragma once

#include <stdint.h>

// Feetech STS3215-compatible slave responder.
//
// Wiring: single DATA wire connected to the ESP32 UART pin (half-duplex,
// no external line driver or direction-control pin required).
//
// This device appears on the bus as ID > 6 (outside the motor range 1–6).
// The ID is compile-time only — WRITE packets are silently ignored, so the
// ID cannot be reassigned over the bus; recompile with a different
// FEETECH_SLAVE_ID to change it.
//
// Register map (read-only):
//   0x38 – PRESENT_POSITION_L: low byte of force in millinewtons
//   0x39 – PRESENT_POSITION_H: high byte of force in millinewtons
//   All other registers read back 0x00.

#define FEETECH_SLAVE_ID        7

// Read-only registers (all zero – this device has no EEPROM identity data)
#define FEETECH_REG_FIRMWARE_MAJOR  0x00
#define FEETECH_REG_FIRMWARE_MINOR  0x01
#define FEETECH_REG_SERVO_SERIES    0x02
#define FEETECH_REG_MODEL_L         0x03
#define FEETECH_REG_MODEL_H         0x04

#define FEETECH_REG_POSITION_L      0x38   // current force, low byte (mN)
#define FEETECH_REG_POSITION_H      0x39   // current force, high byte (mN)

// Initialize UART1 for half-duplex slave communication.
// data_pin: GPIO connected to the servo bus DATA line.
void feetech_responder_init(int data_pin);

// Update the force reading stored in the register map.
// force_n: force in Newtons; encoded as millinewtons, saturating at 65535 (~65.5 N).
void feetech_responder_update(float force_n);

// Poll for one incoming packet and respond if it is addressed to us.
// Call as frequently as possible from loop() – no blocking delay inside.
void feetech_responder_poll(void);
