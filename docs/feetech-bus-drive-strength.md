# Feetech Bus Drive Strength

## Background

The ESP32-C6 GPIO pad drive capability is a hardware property of the output buffer.
It controls how much current the pad can source/sink when driving a signal, and
applies equally in GPIO-register mode and GPIO-matrix (peripheral-driven) mode —
so it affects UART1 TX output on the data pin during slave responses.

The four levels available via `GPIO_DRIVE_CAP_x`:

| Level          | Typical current | Default for        |
|----------------|-----------------|--------------------|
| GPIO_DRIVE_CAP_0 | ~5 mA         | —                  |
| GPIO_DRIVE_CAP_1 | ~10 mA        | —                  |
| GPIO_DRIVE_CAP_2 | ~20 mA        | most GPIOs         |
| GPIO_DRIVE_CAP_3 | ~40 mA        | GPIO12 / GPIO13    |

Source: ESP32-C6 datasheet and ESP-IDF GPIO API reference.

## Current state

The data pin (D3 / GPIO21) uses the factory default, `GPIO_DRIVE_CAP_2` (~20 mA).
The Feetech half-duplex bus operates at 1 Mbps TTL with a pull-up resistor.
At current cable lengths and servo counts this is sufficient — the slave responds
correctly and signal integrity has not been an issue.

## When to upgrade

Consider setting `GPIO_DRIVE_CAP_3` on the data pin if:

- The bus cable is long (> ~0.5 m) and you observe framing errors or missed responses.
- Many servos are connected (high bus capacitance slows the rising/falling edges).
- A scope shows the signal edges are rounded or the voltage swing is marginal.

## How to apply

In `feetech_responder_init()` (or `feetech_master_init()` for master mode), after
`uart_set_pin()` and before `tx_disable()`:

```c
#include <driver/gpio.h>

gpio_set_drive_capability((gpio_num_t)s_data_pin, GPIO_DRIVE_CAP_3);
```

The same call works in the master driver using `fm_data_pin`.

## Notes

- The change is a one-liner and has no downside other than slightly higher power
  draw (~20 mA extra when the pin is actively driven).
- The pad drive capability persists for the lifetime of the session; there is no
  need to set it again before each transmission.
- On a short bench cable with few servos the default CAP_2 is fine; do not change
  it without a concrete reason.
