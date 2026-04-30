#pragma once

// ---------------------------------------------------------------------------
// Seeed XIAO ESP32-C6
// Chip: ESP32-C6 (RISC-V, 160 MHz)
// Pinout: https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/
//         (also in docs/pinout-xiao-c6.md)
// ---------------------------------------------------------------------------

// Onboard user LED (blue, active-LOW)
#define GPIO_LED_BLUE  15

// Arduino D-pin → GPIO mapping
#define GPIO_D0   0    // D0 — ADC
#define GPIO_D1   1    // D1 — ADC
#define GPIO_D2   2    // D2 — ADC
#define GPIO_D3   21   // D3 — digital only
#define GPIO_D4   22   // D4 — I2C SDA
#define GPIO_D5   23   // D5 — I2C SCL
#define GPIO_D6   16   // D6 — UART TX
#define GPIO_D7   17   // D7 — UART RX
#define GPIO_D8   19   // D8 — SPI CLK
#define GPIO_D9   20   // D9 — SPI MISO
#define GPIO_D10  18   // D10 — SPI MOSI
