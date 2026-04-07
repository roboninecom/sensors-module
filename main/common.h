#pragma once

// ---- Board selection ----
// Uncomment to build for ESP32-C3 Super Mini; leave commented for Arduino Nano ESP32.
// Also update the BOARD variable at the top of build.sh.
// #define BOARD_SUPER_MINI

// ---------------------------------------------------------------------------
// Arduino Nano ESP32 (default)
// Chip: ESP32-S3
// Pinout: https://docs.arduino.cc/tutorials/nano-esp32/cheat-sheet/#esp32-pin-map
// ---------------------------------------------------------------------------
#ifndef BOARD_SUPER_MINI

// Useful GPIO aliases
#define GPIO_D2   5
#define GPIO_D3   6
#define GPIO_D4   7
#define GPIO_D5   8
#define GPIO_D6   9
#define GPIO_D7   10
#define GPIO_D8   17
#define GPIO_D9   18
#define GPIO_D10  21   // SPI CS
#define GPIO_D11  38   // SPI MOSI
#define GPIO_D12  47   // SPI MISO
#define GPIO_D13  48   // SPI SCK / built-in LED

#define GPIO_A0   1
#define GPIO_A1   2
#define GPIO_A2   3    // = A2
#define GPIO_A3   4    // = A3
#define GPIO_A4   11   // I2C SDA
#define GPIO_A5   12   // I2C SCL
#define GPIO_A6   13
#define GPIO_A7   14

#define GPIO_TX0  43   // Serial TX (fixed)
#define GPIO_RX0  44   // Serial RX (fixed)

// Onboard LEDs
#define GPIO_LED       48   // D13 – main LED
#define GPIO_LED_RED   46   // B0  – RGB red   (strapping pin, use with care)
#define GPIO_LED_GREEN  0   // B1  – RGB green (strapping pin, use with care)
#define GPIO_LED_BLUE  45   //      – RGB blue  (strapping pin, use with care)

#endif  // !BOARD_SUPER_MINI

// ---------------------------------------------------------------------------
// ESP32-C3 Super Mini (alternative)
// Pinout: https://randomnerdtutorials.com/getting-started-esp32-c3-super-mini/
// ---------------------------------------------------------------------------
#ifdef BOARD_SUPER_MINI

// TODO: verify actual wiring before use
#define SENSOR_HIGH_FORCE  1   // GPIO1 = ADC1_CH1 – high-force channel
#define SENSOR_LOW_FORCE   2   // GPIO2 = ADC1_CH2 – low-force channel (strapping pin!)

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

#endif  // BOARD_SUPER_MINI
