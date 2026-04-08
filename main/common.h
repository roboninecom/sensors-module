#pragma once

// ---------------------------------------------------------------------------
// ESP32-C3 Super Mini
// Chip: ESP32-C3
// Pinout: https://randomnerdtutorials.com/getting-started-esp32-c3-super-mini/
//         (also in docs/pinout-super-mini.md)
// ---------------------------------------------------------------------------

#define GPIO_0   0    // ADC1_CH0
#define GPIO_1   1    // ADC1_CH1
#define GPIO_2   2    // ADC1_CH2 — strapping pin (affects boot mode)
#define GPIO_3   3    // ADC1_CH3
#define GPIO_4   4    // ADC1_CH4 / SPI_SCK
#define GPIO_5   5    // ADC1_CH5 / SPI_MISO
#define GPIO_6   6    // SPI_MOSI
#define GPIO_7   7    // SPI_CS
#define GPIO_8   8    // I2C_SDA — strapping pin; onboard blue LED (active LOW)
#define GPIO_9   9    // I2C_SCL — BOOT button
#define GPIO_10  10
#define GPIO_20  20   // UART0_RX
#define GPIO_21  21   // UART0_TX
