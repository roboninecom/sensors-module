# Seeed XIAO ESP32-C6 Pinout

Source: https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/

## Arduino Pin → GPIO Map

| Arduino | GPIO | ADC | Alt function    | Notes |
|---------|------|-----|-----------------|-------|
| D0      | 0    | yes |                 | **SENSOR_HIGH_FORCE** |
| D1      | 1    | yes |                 | **SENSOR_LOW_FORCE** |
| D2      | 2    | yes |                 | |
| D3      | 21   | no  |                 | **FEETECH_DATA_PIN** |
| D4      | 22   | no  | I2C SDA         | |
| D5      | 23   | no  | I2C SCL         | |
| D6      | 16   | no  | UART TX         | |
| D7      | 17   | no  | UART RX         | |
| D8      | 19   | no  | SPI CLK         | |
| D9      | 20   | no  | SPI MISO        | |
| D10     | 18   | no  | SPI MOSI        | |

## ADC

12-bit resolution (0–4095), 0–3.3 V range.  
ADC-capable pins: D0 (GPIO0), D1 (GPIO1), D2 (GPIO2).  
Additional ADC on JTAG header: GPIO4, GPIO5, GPIO6.

## Default Interfaces

| Interface      | Pins                                            |
|----------------|-------------------------------------------------|
| Serial (UART)  | TX=D6/GPIO16, RX=D7/GPIO17                     |
| I2C            | SDA=D4/GPIO22, SCL=D5/GPIO23                   |
| SPI            | CLK=D8/GPIO19, MISO=D9/GPIO20, MOSI=D10/GPIO18 |

## Chip

ESP32-C6, 160 MHz single-core RISC-V, 512 KB SRAM, 4 MB flash.  
Wireless: Wi-Fi 6 (2.4 GHz), BLE 5, IEEE 802.15.4 (Thread/Zigbee).
