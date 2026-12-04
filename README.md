# Lamp_v2 — ESP32-C6 Sunrise Lamp Controller

Single-board **ESP32-C6** firmware replacing an older 2-board (Wi-Fi/HTTP -> GPIO -> Zigbee) sunrise lamp setup.

## Architecture

- **MCU / SDK:** ESP32-C6 on **ESP-IDF v6.0** (OpenOCD: `board/esp32c6-builtin.cfg`)
- **BLE GATT Server (NimBLE):** Receives commands from **Android Tasker** (using Stijn Overtoom's BLE Tasker plugin), where Tasker owns the alarm schedule.
- **Zigbee Coordinator (`esp-zigbee-sdk`):** Controls an IKEA commercial Zigbee bulb over 802.15.4 using BLE + Zigbee software RF coexistence (`CONFIG_ESP_COEX_SW_COEXIST_ENABLE=y`).

## Project Status

- **Step 1 (Done):** Baseline NimBLE peripheral targeting `esp32c6`, verified with Tasker BLE writes (including phone screen locked).
- **Step 2 (Done):** Integrated Zigbee Coordinator (`zb_lamp.c/.h`), 4MB flash partition table (`partitions.csv`), and BLE-to-Zigbee On/Off control:
  - `'1'` — Turn Zigbee bulb ON
  - `'0'` — Turn Zigbee bulb OFF
  - `'t'` / `'T'` — Toggle Zigbee bulb
  - `'j'` / `'J'` — Open Zigbee network (180s permit join)
- **Step 3 (Planned):** Sunrise lamp dimming / color temperature ramp over Zigbee (`Level Control` / `Color Control`).

## Build & Flash

Open an **ESP-IDF v6.0** terminal (or activate the EIM environment), then run:

```powershell
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash monitor
```

> **Windows note:** `CMakeLists.txt` normalizes `IDF_PATH` via `file(TO_CMAKE_PATH ...)` so `project.cmake` handles Windows backslash paths cleanly.
