# Sensors Module

Firmware for a sensors module based on the **ESP32-C3 Super Mini**.  
Part of the Robonine project — reads force data and bridges it to a Feetech servo bus.

## Electrical Diagram

[![Sensor Module Schematic](diagrams/sensor-module.svg)](diagrams/sensor-module.svg)


## Operating Modes

Switch between modes with `#define MASTER_MODE` in `main/main.ino`.

### Slave mode (default)

Sits on the Feetech bus as **ID 7**; serves force data to an upstream master.  
Also streams force readings over USB serial at **115200 baud, ~20 Hz**.

### Master mode

Sole master on the Feetech bus; controls motors (IDs 1–6) and reads the local sensor.  
Exposes everything over **BLE (Nordic UART Service)** so the host sees a transparent Feetech bus — sensor at ID 7, motors at IDs 1–6.

## Building & Flashing

```sh
./build.sh    # compile
./upload.sh   # flash to connected board
```

## References

- [ESP32-C3 Super Mini pinout](https://randomnerdtutorials.com/getting-started-esp32-c3-super-mini/) (also `docs/pinout-super-mini.md`)
