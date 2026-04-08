# ESP32-C3 Super Mini Pinout

Source: https://randomnerdtutorials.com/getting-started-esp32-c3-super-mini/

## GPIO Map

| GPIO | ADC       | Alt function     | Notes |
|------|-----------|------------------|-------|
| 0    | ADC1_CH0  |                  | **SENSOR_HIGH_FORCE** |
| 1    | ADC1_CH1  |                  | **SENSOR_LOW_FORCE** |
| 2    | ADC1_CH2  |                  | Strapping pin (boot mode) |
| 3    | ADC1_CH3  |                  | **FEETECH_DATA_PIN** |
| 4    | ADC1_CH4  | SPI_SCK          | |
| 5    | ADC1_CH5  | SPI_MISO         | |
| 6    |           | SPI_MOSI         | |
| 7    |           | SPI_CS           | |
| 8    |           | I2C_SDA          | Strapping pin; onboard blue LED (active LOW) |
| 9    |           | I2C_SCL / BOOT   | Strapping pin; BOOT button (LOW at power-on = bootloader) |
| 10   |           |                  | |
| 20   |           | UART0_RX         | |
| 21   |           | UART0_TX         | |

## Strapping Pins (use with care)

GPIO 2 — boot mode (HIGH = normal boot). Safe as ADC input after boot.  
GPIO 8 — also onboard blue LED (active LOW). HIGH at power-on = normal boot.  
GPIO 9 — BOOT button (LOW at power-on = bootloader mode). Safe as GPIO after boot.

## Default Interfaces

| Interface      | Pins                                      |
|----------------|-------------------------------------------|
| Serial (UART0) | TX=21, RX=20                              |
| I2C            | SDA=8, SCL=9                              |
| SPI            | SCK=4, MISO=5, MOSI=6, CS=7              |

## ADC

12-bit resolution (0–4095), 0–3.3 V range.  
ADC channels: GPIO 0–5 (ADC1_CH0–CH5). GPIO 2 is a strapping pin; avoid driving it low at boot.

## Chip

ESP32-C3, 160 MHz single-core RISC-V, 400 KB SRAM, 4 MB flash.
