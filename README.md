# Lamp_v2

Single-board ESP32-C6 controller for my sunrise lamp.

I built this to replace an older 2-board setup (Wi-Fi/HTTP -> GPIO -> Zigbee). Everything runs on one ESP32-C6 using NimBLE and the ESP Zigbee SDK with RF coexistence enabled.

Because keeping a BLE connection alive overnight on Android (Samsung Deep Doze) isn't reliable for waking up, the ESP32-C6 runs the wake-up countdown timer itself (`esp_timer` on the 40 MHz crystal). Tasker only connects over BLE while I'm awake to sync the countdown (e.g. `A27000`), gets an ACK back, and disconnects. When the countdown hits zero, the ESP32-C6 sends Zigbee ON to the IKEA bulb (retried 3 times, 500 ms apart).

## Hardware and tools

- Board: ESP32-C6 (4 MB flash, OpenOCD `board/esp32c6-builtin.cfg`)
- SDK: ESP-IDF v6.0, `esp-zigbee-lib` (~1.6.0), `esp-zboss-lib` (~1.6.0)
- Lamp: IKEA Zigbee bulb
- Phone side: Android Tasker + Stijn Overtoom's BLE Tasker Plugin

## BLE setup

In the BLE Tasker Plugin `Connect` action, enable `Override characteristics` and use:

- Device name: `nimble-bleprph` (Legacy 1M advertising)
- Service UUID: `59462f12-9543-9999-12c8-58b459a2712d`
- Read / Write characteristic UUID: `33333333-2222-2222-1111-111100000000`

Commands (`Send Message`, plain text):

- `1`: turn bulb on (ACK: `OK ON`)
- `0`: turn bulb off (ACK: `OK OFF`)
- `t` or `T`: toggle bulb (ACK: `OK TOGGLE`)
- `j` or `J`: open Zigbee network for 180s to pair a bulb (ACK: `OK JOIN 180s`)
- `A<seconds>`: arm one-shot wake-up alarm, e.g. `A27000` for 7.5 hours, `A10` for a 10s test, `A0` to cancel (ACK: `OK ARM <seconds>s`)
- `C` or `c`: cancel armed alarm (ACK: `OK CANCEL`)
- `S` or `s`: check alarm status (ACK: `OK REM <seconds>s` or `OK IDLE`)

## Tasker setup

Profile: `Event -> Date/Time -> Alarm Changed` -> linked to a task (`Sync Lamp Alarm`):

1. `System -> Test Next Alarm` (sets `%na_time_to_alarm_seconds`; use a negative *Minutes Difference* if you want the lamp on before the phone alarm)
2. `BLE Tasker Plugin -> Disconnect` (*Continue Task After Error* checked)
3. `Wait` (2-10s)
4. `BLE Tasker Plugin -> Connect` (your ESP32-C6 BLE MAC + overridden UUIDs above)
5. `Wait` (4-10s)
6. `BLE Tasker Plugin -> Send Message`: `A%na_time_to_alarm_seconds` (`If %na_time_to_alarm_seconds > 0`)
7. `BLE Tasker Plugin -> Send Message`: `C` (`If %na_time_to_alarm_seconds !Set`)
8. `Wait` (1s)
9. `BLE Tasker Plugin -> Disconnect`

## Files

- `main/main.c`: initializes NVS, Zigbee, and NimBLE
- `main/gatt_svr.c`: GATT server accepting text commands (up to 31 chars) and sending ASCII ACKs back via notify/indicate
- `main/zb_lamp.c`, `main/zb_lamp.h`: Zigbee coordinator, auto-bind on join, `esp_timer` wake-up countdown, and ZCL On/Off commands with retry
- `partitions.csv`: 4 MB layout with a 2 MB `factory` partition plus `zb_storage` and `zb_fct`
- `sdkconfig.defaults`: NimBLE (Legacy 1M advertising), Zigbee coordinator (`CONFIG_ZB_ZCZR`), mbedTLS, and coexistence settings
- `CMakeLists.txt`: normalizes Windows `IDF_PATH` with `file(TO_CMAKE_PATH ...)`
- `state.md`: running summary of completed milestones and current config

## Build and flash

From an ESP-IDF v6.0 terminal:

```powershell
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash monitor
```

## Next

Add Zigbee level and color temperature ramping when the alarm timer fires.
