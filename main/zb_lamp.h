#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize Zigbee platform and start the Coordinator task.
 */
esp_err_t zb_lamp_init(void);

/**
 * @brief Dispatch a 1-byte BLE command to the Zigbee Coordinator.
 *
 * Supported commands:
 *   '1' - Turn Zigbee light ON
 *   '0' - Turn Zigbee light OFF
 *   't' / 'T' - Toggle Zigbee light
 *   'j' / 'J' - Open Zigbee network for 180s (permit join)
 */
void zb_lamp_handle_ble_cmd(uint8_t cmd);

#ifdef __cplusplus
}
#endif
