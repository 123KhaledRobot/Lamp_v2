# Project State — Lamp_v2

Current working state of the single-board ESP32-C6 Sunrise Lamp controller.

## Hardware & Environment

- **Board:** ESP32-C6FH4 (4 MB embedded flash, USB-Serial/JTAG on `COM5`, OpenOCD `board/esp32c6-builtin.cfg`)
- **SDK:** ESP-IDF v6.0, `espressif/esp-zigbee-lib` (1.6.8), `espressif/esp-zboss-lib` (1.6.4)
- **Lamp:** IKEA commercial Zigbee bulb (paired to this coordinator)
- **Client:** Samsung Galaxy A34 running Android Tasker + Stijn Overtoom's BLE Tasker Plugin (`nl.steinov.bletaskerplugin`)

## Completed & Verified

1. **Step 1 — ESP32-C6 NimBLE baseline**
   - Fixed Windows backslash `IDF_PATH` CMake escape error in `CMakeLists.txt` via `file(TO_CMAKE_PATH ...)`.
   - Built, flashed, and verified BLE GATT writes from Tasker (both screen unlocked and locked).

2. **Step 2 — Zigbee Coordinator + RF Coexistence**
   - Added `main/zb_lamp.c` and `main/zb_lamp.h` (Zigbee Coordinator on all 2.4 GHz channels, auto-binds On/Off lights on device announce).
   - Added 4 MB `partitions.csv` (`2M` `factory` at `0x10000`, `zb_storage` at `0x210000`, `zb_fct` at `0x214000`) and migrated existing pairing data from `0xf1000` so the IKEA bulb stayed paired.
   - Enabled BLE + IEEE 802.15.4 software coexistence (`CONFIG_ESP_COEX_SW_COEXIST_ENABLE=y`) and Zigbee mbedTLS options in `sdkconfig.defaults`.
   - Verified BLE-triggered Zigbee ON/OFF/TOGGLE on the IKEA bulb.

3. **Repo cleanup**
   - Removed unused `bleprph` example files (`tutorial/`, `sdkconfig.ci.*`, `sdkconfig.defaults.*`).
   - Added `.gitignore` and rewrote `README.md`.

4. **Reliability upgrade (Option B — On-device alarm timer)**
   - Holding a BLE connection overnight on Samsung One UI failed due to Deep Doze and stale plugin GATT state (`already connected`, `no valid GATT Service found`).
   - Moved the wake-up timer onto the ESP32-C6 (`esp_timer` on the 40 MHz crystal) with 3× Zigbee ON retries spaced 500 ms apart.
   - Upgraded `main/gatt_svr.c` to multi-byte text commands (up to 31 chars) with ASCII ACK replies via notify/indicate.
   - Switched to Legacy 1M BLE advertising (`nimble-bleprph`, `CONFIG_BT_NIMBLE_EXT_ADV=n`, `CONFIG_EXAMPLE_EXTENDED_ADV=n`) for faster reconnects.
   - Configured Tasker profile (`Event -> Date/Time -> Alarm Changed`) to run `Sync Lamp Alarm`: `Test Next Alarm` -> `Disconnect` -> `Wait` -> `Connect` -> `Wait` -> `Send A%na_time_to_alarm_seconds` (if `> 0`) / `Send C` (if `!Set`) -> `Wait` -> `Disconnect`.
   - Verified end-to-end: bulb turns on automatically when the countdown expires, even with the phone completely shut down.

## Current BLE & Command Reference

- **MAC:** `<ESP32_BLE_MAC>` (printed in boot log as `Bluetooth MAC`)
- **Device Name:** `nimble-bleprph`
- **Service UUID:** `59462f12-9543-9999-12c8-58b459a2712d`
- **Characteristic UUID:** `33333333-2222-2222-1111-111100000000`
- **Commands:** `1` (ON), `0` (OFF), `t`/`T` (Toggle), `j`/`J` (Permit join 180s), `A<seconds>` (Arm alarm), `C` (Cancel alarm), `S` (Status)

## Next (Step 3)

- Add Zigbee `Level Control` / `Color Control` sunrise brightness and color-temperature ramping when the ESP32-C6 alarm timer fires.
