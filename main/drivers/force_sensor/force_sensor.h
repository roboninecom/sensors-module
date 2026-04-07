#pragma once

#include <stdint.h>

// Dual-channel FSR (Force Sensing Resistor) driver.
//
// Each channel is a voltage divider: Vcc → R_fsr → node → R_ref → GND.
// The ADC reads the node voltage. The HARD channel (small R_ref) has better
// resolution at high forces; the SOFT channel (large R_ref) at low forces.
// Both channels are converted to Newtons independently, then averaged.

// Reference resistor values (kΩ) – adjust to match your actual components.
#define R_REF_HARD_KOHM  0.992f
#define R_REF_SOFT_KOHM  9.88f

// Initialize both ADC channels.
// pin_hard: pin for the HARD channel (small reference resistor)
// pin_soft: pin for the SOFT channel (large reference resistor)
// Call once during setup().
void force_sensor_init(int pin_hard, int pin_soft);

// Read both channels, convert to Newtons, and return the averaged force.
float force_sensor_read(void);
