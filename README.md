# Sensors Module

Firmware for a sensors module based on the **Seeed XIAO ESP32-C6**.  
Part of the Robonine project — reads force data and bridges it to a Feetech servo bus.

## Electrical Diagram

[![Sensor Module Schematic](diagrams/sensor-module.svg)](diagrams/sensor-module.svg)


## Operating Mode

Sits on the Feetech bus as **ID 7**; serves force data to an upstream master.  
Also streams force readings over USB serial at **115200 baud, ~20 Hz**.

## Building & Flashing

```sh
./build.sh    # compile
./upload.sh   # flash to connected board
```

## References

- [Seeed XIAO ESP32-C6 getting started](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/) (also `docs/pinout-xiao-c6.md`)
