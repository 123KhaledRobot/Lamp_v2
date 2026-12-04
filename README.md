# Lamp_v2 — ESP32-C6 Sunrise Lamp Controller

Single-board **ESP32-C6** firmware that replaces an older 2-board setup (`Wi-Fi/HTTP -> GPIO -> Zigbee`) by running a **NimBLE GATT server** and **Zigbee Coordinator** (`esp-zigbee-sdk`) together with software RF coexistence.

**Android Tasker** owns the alarm schedule and triggers lamp commands over BLE (verified working even with the phone screen locked), and the ESP32-C6 translates those commands into Zigbee ZCL messages for an **IKEA commercial Zigbee bulb**.

---

## Hardware & Stack

| Component | Details |
| :--- | :--- |
| **MCU** | ESP32-C6 (4 MB flash, OpenOCD: `board/esp32c6-builtin.cfg`) |
| **SDK** | ESP-IDF v6.0 |
| **BLE Stack** | NimBLE GATT Server (`nimble-bleprph-e`) |
| **Zigbee Stack** | `espressif/esp-zigbee-lib` (~1.6.0) + `espressif/esp-zboss-lib` (~1.6.0), Coordinator (`ZCZR`) |
| **Coexistence** | Internal SW RF Coexistence (`CONFIG_ESP_COEX_SW_COEXIST_ENABLE=y`) |
| **Client** | Android Tasker + Stijn Overtoom's BLE Tasker Plugin |
| **Lamp** | IKEA commercial Zigbee bulb |

---

## BLE GATT & Command Reference

Configure **BLE Tasker Plugin -> Connect** with **Override characteristics** enabled:

- **Advertised Name:** `nimble-bleprph-e`
- **Service UUID:** `59462f12-9543-9999-12c8-58b459a2712d`
- **Characteristic UUID (Read / Write / Notify / Indicate):** `33333333-2222-2222-1111-111100000000`

Send a **1-byte** UTF-8 character via **Send Message**:

| Byte | Action |
| :---: | :--- |
| `1` | Turn Zigbee bulb **ON** |
| `0` | Turn Zigbee bulb **OFF** |
| `t` / `T` | **Toggle** Zigbee bulb |
| `j` / `J` | Open Zigbee network for **180s** (permit join for pairing) |

---

## Project Layout

```text
├── CMakeLists.txt          # Top-level project config (normalizes Windows IDF_PATH)
├── partitions.csv          # 4MB flash layout (2MB factory + zb_storage + zb_fct)
├── sdkconfig.defaults      # ESP32-C6 NimBLE, Zigbee Coordinator, mbedTLS & coex defaults
└── main/
    ├── main.c              # NVS, Zigbee, and NimBLE initialization + GAP callbacks
    ├── gatt_svr.c          # GATT server dispatching 1-byte writes to zb_lamp
    ├── zb_lamp.c / .h      # Zigbee Coordinator, auto-bind on join, ZCL On/Off sender
    ├── bleprph.h           # Shared BLE declarations
    ├── idf_component.yml   # Component dependencies (esp-zigbee-lib, esp-zboss-lib, utils)
    └── Kconfig.projbuild   # BLE security/advertising menuconfig options
```

---

## Build & Flash

Activate your **ESP-IDF v6.0** environment, then run:

```powershell
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash monitor
```

> **Windows note:** `CMakeLists.txt` normalizes `$ENV{IDF_PATH}` with `file(TO_CMAKE_PATH ...)` before including `project.cmake` to avoid CMake backslash escape errors.

---

## Roadmap

- [x] **Step 1:** NimBLE peripheral on ESP32-C6 + Tasker BLE writes verified (screen unlocked & locked)
- [x] **Step 2:** Zigbee Coordinator + IKEA bulb On/Off/Toggle over BLE with RF coexistence
- [ ] **Step 3:** Sunrise lamp dimming & color-temperature ramp (`Level Control` / `Color Control`)
