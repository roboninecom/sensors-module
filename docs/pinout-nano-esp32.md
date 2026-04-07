# Arduino Nano ESP32 Pinout

Source: https://docs.arduino.cc/tutorials/nano-esp32/cheat-sheet/#esp32-pin-map

## Arduino Pin → ESP32-S3 GPIO Map

| Arduino Pin | GPIO | Notes |
|-------------|------|-------|
| A0          | 1    | Analog / DTR |
| A1          | 2    | Analog |
| A2          | 3    | Analog — **SENSOR_HIGH_FORCE** |
| A3          | 4    | Analog — **SENSOR_LOW_FORCE** |
| A4          | 11   | Analog / I2C SDA |
| A5          | 12   | Analog / I2C SCL |
| A6          | 13   | Analog |
| A7          | 14   | Analog |
| D0 (RX0)    | 44   | Serial RX (fixed) |
| D1 (TX0)    | 43   | Serial TX (fixed) |
| D2          | 5    | Digital I/O |
| D3          | 6    | Digital I/O / CTS |
| D4          | 7    | Digital I/O / DSR |
| D5          | 8    | Digital I/O |
| D6          | 9    | Digital I/O |
| D7          | 10   | Digital I/O / I2S Clock |
| D8          | 17   | Digital I/O / I2S Frame Sync |
| D9          | 18   | Digital I/O / I2S Data |
| D10         | 21   | SPI Chip Select (SS) |
| D11         | 38   | SPI MOSI |
| D12         | 47   | SPI MISO |
| D13         | 48   | SPI SCK / **built-in LED** |
| B0          | 46   | RGB Red LED — strapping pin |
| B1          | 0    | RGB Green LED — strapping pin |
| (RGB Blue)  | 45   | RGB Blue LED — strapping pin |

## Strapping Pins (avoid or use with care)

GPIO 0, 3, 45, 46 — control bootloader and flash modes at power-on.

## Default Interfaces

| Interface | Pins |
|-----------|------|
| Serial (UART0) | TX=43 (D1), RX=44 (D0) — fixed |
| I2C | SDA=11 (A4), SCL=12 (A5) |
| SPI | CS=21 (D10), MOSI=38 (D11), MISO=47 (D12), CLK=48 (D13) |

## ADC

12-bit resolution (0–4095), 0–3.3 V range (with `ADC_11db` attenuation).
All analog pins (A0–A7) support ADC. GPIOs 1–20 generally support analog input.

## Chip

ESP32-S3, 240 MHz dual-core, 512 KB SRAM + 8 MB PSRAM (on Nano ESP32).
