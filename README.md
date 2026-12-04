# Lamp_v2 — ESP32-C6 Sunrise Lamp Controller

Single-board **ESP32-C6** firmware replacing an older 2-board (Wi-Fi/HTTP -> GPIO -> Zigbee) sunrise lamp setup.

## Architecture

- **MCU / SDK:** ESP32-C6 on **ESP-IDF v6.0** (OpenOCD: `board/esp32c6-builtin.cfg`)
- **BLE GATT Server (NimBLE):** Receives lamp/sunrise commands from **Android Tasker** (using Stijn Overtoom's BLE Tasker plugin / BLE app), where Tasker owns the alarm schedule.
- **Zigbee Coordinator (`esp-zigbee-sdk`):** Controls the Zigbee lamp over 802.15.4 using BLE + Zigbee RF coexistence *(planned in Step 2)*.

## Project Status

- **Step 1 (Current):** Baseline NimBLE peripheral (`bleprph` starting point) targeting `esp32c6`, verifying build/flash and reliable BLE GATT writes from Tasker (including while the phone screen is locked).
- **Step 2 (Planned):** Custom Sunrise Lamp GATT command protocol, Zigbee Coordinator switch on/off integration, and RF coexistence tuning.

## Build & Flash

Open an **ESP-IDF v6.0** terminal (or activate the EIM environment), then run:

```powershell
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash monitor
```

> **Windows note:** `CMakeLists.txt` normalizes `IDF_PATH` via `file(TO_CMAKE_PATH ...)` so `sdkconfig_defaults` does not fail CMake parsing on backslash paths.
