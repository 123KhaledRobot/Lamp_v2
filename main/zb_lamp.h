#pragma once

#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize Zigbee platform, alarm timer, and start the Coordinator task.
 */
esp_err_t zb_lamp_init(void);

/**
 * @brief Dispatch a text BLE command to the Zigbee Coordinator / alarm timer.
 *
 * Supported commands (leading/trailing whitespace stripped):
 *   "1"           - Turn Zigbee light ON
 *   "0"           - Turn Zigbee light OFF
 *   "t" / "T"     - Toggle Zigbee light
 *   "j" / "J"     - Open Zigbee network for 180s (permit join)
 *   "A<seconds>"  - Arm one-shot countdown alarm (e.g. "A27000"; "A0" cancels)
 *   "C" / "c"     - Cancel armed alarm
 *   "S" / "s"     - Query alarm status ("OK REM <sec>s" or "OK IDLE")
 *
 * @param cmd        Null-terminated command string.
 * @param resp       Buffer for short ASCII ACK/status reply (may be NULL).
 * @param resp_size  Size of @p resp in bytes.
 */
void zb_lamp_handle_ble_cmd(const char *cmd, char *resp, size_t resp_size);

#ifdef __cplusplus
}
#endif
