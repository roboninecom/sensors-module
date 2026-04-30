# Sensors Module

Firmware for a sensors module based on the **Seeed XIAO ESP32-C6**.  
Part of the Robonine project — reads force data and bridges it to a Feetech servo bus.

## Electrical Diagram

[![Sensor Module Schematic](diagrams/sensor-module.svg)](diagrams/sensor-module.svg)


## Operating Modes

The device selects its mode at boot and stays in it until reboot.

### Mode 1 — Passive Sensor (Slave)

Activated when a USB-connected host is already running control software: the software acts as Feetech bus master, and the first valid packet addressed to ID 7 permanently latches the device into slave mode.

- Sits on the Feetech bus as **ID 7**, answering PING and READ requests with force sensor data
- LED **off**

### Mode 2 — Bluetooth Bus Master

Activated when no external master is present on the bus and the user applies force to both FSR sensors simultaneously (the "handshake"). The device checks for this every 250 ms on startup.

- Becomes **Feetech bus master**, bridging BT commands to servos (IDs 1–6) and handling ID 7 locally
- Advertises over **BLE** as `soarm-robonine` (Nordic UART Service)
- LED **blinks: 50 ms on / 1000 ms off**

If a USB host connects to the bus while already in Mode 2, the device isolates itself electrically and continues serving the BT client. Disconnecting USB restores full BT control without a reboot.

## Building & Flashing

```sh
./build.sh    # compile
./upload.sh   # flash to connected board
./monitor.sh  # monitor the connection when debugging is on
```

## References

- [Seeed XIAO ESP32-C6 getting started](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/) (also `docs/pinout-xiao-c6.md`)
