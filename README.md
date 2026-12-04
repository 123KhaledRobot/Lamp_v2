# Lamp_v2

Single-board ESP32-C6 controller for my sunrise lamp.

I built this to replace an older 2-board setup (Wi-Fi/HTTP -> GPIO -> Zigbee). Here everything runs on one ESP32-C6 using NimBLE and the ESP Zigbee SDK with RF coexistence enabled. Alarm scheduling stays on Android in Tasker, which triggers the lamp over BLE using Stijn Overtoom's BLE Tasker Plugin.

## Hardware and tools

- Board: ESP32-C6 (4 MB flash, OpenOCD `board/esp32c6-builtin.cfg`)
- SDK: ESP-IDF v6.0, `esp-zigbee-lib` (~1.6.0), `esp-zboss-lib` (~1.6.0)
- Lamp: IKEA Zigbee bulb
- Phone side: Android Tasker + BLE Tasker Plugin

## BLE setup

In the BLE Tasker Plugin `Connect` action, enable `Override characteristics` and use:

- Device name: `nimble-bleprph-e`
- Service UUID: `59462f12-9543-9999-12c8-58b459a2712d`
- Read / Write characteristic UUID: `33333333-2222-2222-1111-111100000000`

Current 1-byte commands (`Send Message`):

- `1`: turn bulb on
- `0`: turn bulb off
- `t` or `T`: toggle bulb
- `j` or `J`: open Zigbee network for 180s to pair a bulb

## Files

- `main/main.c`: initializes NVS, Zigbee, and NimBLE
- `main/gatt_svr.c`: GATT server, forwards 1-byte writes to `zb_lamp`
- `main/zb_lamp.c`, `main/zb_lamp.h`: Zigbee coordinator, auto-binds On/Off bulbs on join, sends ZCL On/Off commands
- `partitions.csv`: 4 MB layout with a 2 MB `factory` partition plus `zb_storage` and `zb_fct` (the stock 900 KB Zigbee app partition is too small for NimBLE + Zigbee together)
- `sdkconfig.defaults`: NimBLE, Zigbee coordinator (`CONFIG_ZB_ZCZR`), mbedTLS, and coexistence settings
- `CMakeLists.txt`: converts Windows `IDF_PATH` backslashes with `file(TO_CMAKE_PATH ...)` so `project.cmake` doesn't choke on `\e`

## Build and flash

From an ESP-IDF v6.0 terminal:

```powershell
idf.py set-target esp32c6
idf.py build
idf.py -p COM5 flash monitor
```

## Next

Add Zigbee level and color temperature ramping for the sunrise wake-up sequence.
