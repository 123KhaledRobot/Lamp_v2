#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ha/esp_zigbee_ha_standard.h"
#include "zcl_utility.h"
#include "zb_lamp.h"

#if defined ZB_ED_ROLE
#error Define ZB_ZCZR in sdkconfig to compile Zigbee Coordinator code.
#endif

#define MAX_CHILDREN                10
#define INSTALLCODE_POLICY_ENABLE   false
#define HA_ONOFF_SWITCH_ENDPOINT    1
#define MAX_ALARM_SECONDS           (7UL * 24UL * 3600UL)
#define ALARM_ON_RETRY_COUNT        3
#define ALARM_ON_RETRY_INTERVAL_MS  500

#ifdef ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK
#define ZB_LAMP_CHANNEL_MASK        ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK
#else
#define ZB_LAMP_CHANNEL_MASK        (0x07FFF800UL)
#endif

#define ESP_MANUFACTURER_NAME       "\x09" "ESPRESSIF"
#define ESP_MODEL_IDENTIFIER        "\x07" CONFIG_IDF_TARGET

#define ESP_ZB_ZC_CONFIG()                                      \
    {                                                           \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_COORDINATOR,          \
        .install_code_policy = INSTALLCODE_POLICY_ENABLE,       \
        .nwk_cfg.zczr_cfg = {                                   \
            .max_children = MAX_CHILDREN,                       \
        },                                                      \
    }

#define ESP_ZB_DEFAULT_RADIO_CONFIG()                           \
    {                                                           \
        .radio_mode = ZB_RADIO_MODE_NATIVE,                     \
    }

#define ESP_ZB_DEFAULT_HOST_CONFIG()                            \
    {                                                           \
        .host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE,   \
    }

typedef struct {
    esp_zb_ieee_addr_t ieee_addr;
    uint8_t endpoint;
    uint16_t short_addr;
} light_bulb_device_params_t;

static const char *TAG = "ZB_LAMP";
static volatile bool s_zb_ready = false;

static esp_timer_handle_t s_alarm_timer = NULL;
static volatile bool s_alarm_armed = false;
static int64_t s_alarm_fire_us = 0;

static void bdb_start_top_level_commissioning_cb(uint8_t mode_mask)
{
    ESP_RETURN_ON_FALSE(esp_zb_bdb_start_top_level_commissioning(mode_mask) == ESP_OK, , TAG,
                        "Failed to start Zigbee BDB commissioning");
}

static void bind_cb(esp_zb_zdp_status_t zdo_status, void *user_ctx)
{
    light_bulb_device_params_t *light = (light_bulb_device_params_t *)user_ctx;
    if (zdo_status == ESP_ZB_ZDP_STATUS_SUCCESS) {
        ESP_LOGI(TAG, "Bound successfully!");
        if (light) {
            ESP_LOGI(TAG, "Bound light short=0x%04x endpoint=%d", light->short_addr, light->endpoint);
        }
    } else {
        ESP_LOGW(TAG, "Bind failed (status=0x%x)", zdo_status);
    }
    free(light);
}

static void user_find_cb(esp_zb_zdp_status_t zdo_status, uint16_t addr, uint8_t endpoint, void *user_ctx)
{
    if (zdo_status == ESP_ZB_ZDP_STATUS_SUCCESS) {
        ESP_LOGI(TAG, "Found On/Off light at short=0x%04x endpoint=%d", addr, endpoint);
        light_bulb_device_params_t *light = (light_bulb_device_params_t *)malloc(sizeof(light_bulb_device_params_t));
        if (!light) {
            ESP_LOGE(TAG, "Out of memory allocating light params");
            return;
        }
        light->endpoint = endpoint;
        light->short_addr = addr;
        esp_zb_ieee_address_by_short(light->short_addr, light->ieee_addr);

        esp_zb_zdo_bind_req_param_t bind_req = {0};
        esp_zb_get_long_address(bind_req.src_address);
        bind_req.src_endp = HA_ONOFF_SWITCH_ENDPOINT;
        bind_req.cluster_id = ESP_ZB_ZCL_CLUSTER_ID_ON_OFF;
        bind_req.dst_addr_mode = ESP_ZB_ZDO_BIND_DST_ADDR_MODE_64_BIT_EXTENDED;
        memcpy(bind_req.dst_address_u.addr_long, light->ieee_addr, sizeof(esp_zb_ieee_addr_t));
        bind_req.dst_endp = endpoint;
        bind_req.req_dst_addr = esp_zb_get_short_address();
        ESP_LOGI(TAG, "Binding On/Off cluster...");
        esp_zb_zdo_device_bind_req(&bind_req, bind_cb, (void *)light);
    } else {
        ESP_LOGW(TAG, "Find On/Off light failed (status=0x%x)", zdo_status);
    }
}

void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = *p_sg_p;
    esp_zb_zdo_signal_device_annce_params_t *dev_annce_params = NULL;

    switch (sig_type) {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        ESP_LOGI(TAG, "Initialize Zigbee stack");
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
        break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err_status == ESP_OK) {
            s_zb_ready = true;
            ESP_LOGI(TAG, "Device started up in %sfactory-reset mode", esp_zb_bdb_is_factory_new() ? "" : "non-");
            if (esp_zb_bdb_is_factory_new()) {
                ESP_LOGI(TAG, "Start network formation");
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_FORMATION);
            } else {
                esp_zb_bdb_open_network(180);
                ESP_LOGI(TAG, "Device rebooted, network open for 180s");
            }
        } else {
            ESP_LOGE(TAG, "Failed to initialize Zigbee stack (status: %s)", esp_err_to_name(err_status));
        }
        break;
    case ESP_ZB_BDB_SIGNAL_FORMATION:
        if (err_status == ESP_OK) {
            esp_zb_ieee_addr_t extended_pan_id;
            esp_zb_get_extended_pan_id(extended_pan_id);
            ESP_LOGI(TAG,
                     "Formed network (ExtPAN: %02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x, PAN: 0x%04hx, Ch: %d, Short: 0x%04hx)",
                     extended_pan_id[7], extended_pan_id[6], extended_pan_id[5], extended_pan_id[4],
                     extended_pan_id[3], extended_pan_id[2], extended_pan_id[1], extended_pan_id[0],
                     esp_zb_get_pan_id(), esp_zb_get_current_channel(), esp_zb_get_short_address());
            esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
        } else {
            ESP_LOGI(TAG, "Restart network formation (status: %s)", esp_err_to_name(err_status));
            esp_zb_scheduler_alarm((esp_zb_callback_t)bdb_start_top_level_commissioning_cb,
                                   ESP_ZB_BDB_MODE_NETWORK_FORMATION, 1000);
        }
        break;
    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err_status == ESP_OK) {
            ESP_LOGI(TAG, "Network steering started");
        }
        break;
    case ESP_ZB_ZDO_SIGNAL_DEVICE_ANNCE:
        dev_annce_params = (esp_zb_zdo_signal_device_annce_params_t *)esp_zb_app_signal_get_params(p_sg_p);
        ESP_LOGI(TAG, "Device commissioned or rejoined (short: 0x%04hx)", dev_annce_params->device_short_addr);
        esp_zb_zdo_match_desc_req_param_t cmd_req = {
            .dst_nwk_addr = dev_annce_params->device_short_addr,
            .addr_of_interest = dev_annce_params->device_short_addr,
        };
        esp_zb_zdo_find_on_off_light(&cmd_req, user_find_cb, NULL);
        break;
    case ESP_ZB_NWK_SIGNAL_PERMIT_JOIN_STATUS:
        if (err_status == ESP_OK) {
            uint8_t duration = *(uint8_t *)esp_zb_app_signal_get_params(p_sg_p);
            if (duration) {
                ESP_LOGI(TAG, "Network (0x%04hx) open for %d seconds", esp_zb_get_pan_id(), duration);
            } else {
                ESP_LOGW(TAG, "Network (0x%04hx) closed for joining", esp_zb_get_pan_id());
            }
        }
        break;
    default:
        ESP_LOGI(TAG, "ZDO signal: %s (0x%x), status: %s",
                 esp_zb_zdo_signal_to_string(sig_type), sig_type, esp_err_to_name(err_status));
        break;
    }
}

static void esp_zb_task(void *pvParameters)
{
    esp_zb_cfg_t zb_nwk_cfg = ESP_ZB_ZC_CONFIG();
    esp_zb_init(&zb_nwk_cfg);

    esp_zb_on_off_switch_cfg_t switch_cfg = ESP_ZB_DEFAULT_ON_OFF_SWITCH_CONFIG();
    esp_zb_ep_list_t *ep_list = esp_zb_on_off_switch_ep_create(HA_ONOFF_SWITCH_ENDPOINT, &switch_cfg);
    zcl_basic_manufacturer_info_t info = {
        .manufacturer_name = ESP_MANUFACTURER_NAME,
        .model_identifier = ESP_MODEL_IDENTIFIER,
    };

    esp_zcl_utility_add_ep_basic_manufacturer_info(ep_list, HA_ONOFF_SWITCH_ENDPOINT, &info);
    esp_zb_device_register(ep_list);
    esp_zb_set_primary_network_channel_set(ZB_LAMP_CHANNEL_MASK);
    ESP_ERROR_CHECK(esp_zb_start(false));
    esp_zb_stack_main_loop();
}

static void zb_lamp_send_onoff_locked(uint8_t cmd_id, const char *label)
{
    esp_zb_zcl_on_off_cmd_t cmd_req = {
        .zcl_basic_cmd.src_endpoint = HA_ONOFF_SWITCH_ENDPOINT,
        .address_mode = ESP_ZB_APS_ADDR_MODE_DST_ADDR_ENDP_NOT_PRESENT,
        .on_off_cmd_id = cmd_id,
    };
    esp_zb_zcl_on_off_cmd_req(&cmd_req);
    ESP_LOGI(TAG, "Sent Zigbee On/Off command: %s", label);
}

static bool zb_lamp_send_onoff(uint8_t cmd_id, const char *label)
{
    if (!s_zb_ready) {
        ESP_LOGW(TAG, "Zigbee stack not ready yet; ignoring %s", label);
        return false;
    }
    esp_zb_lock_acquire(portMAX_DELAY);
    zb_lamp_send_onoff_locked(cmd_id, label);
    esp_zb_lock_release();
    return true;
}

static void alarm_retry_on_cb(uint8_t remaining_tries)
{
    if (!s_zb_ready || remaining_tries == 0) {
        return;
    }
    zb_lamp_send_onoff_locked(ESP_ZB_ZCL_CMD_ON_OFF_ON_ID, "ALARM ON");
    if (remaining_tries > 1) {
        esp_zb_scheduler_alarm(alarm_retry_on_cb, remaining_tries - 1, ALARM_ON_RETRY_INTERVAL_MS);
    }
}

static void alarm_timer_cb(void *arg)
{
    s_alarm_armed = false;
    s_alarm_fire_us = 0;
    ESP_LOGI(TAG, "Sunrise alarm timer fired! Sending Zigbee ON (%dx)", ALARM_ON_RETRY_COUNT);
    if (!s_zb_ready) {
        ESP_LOGE(TAG, "Zigbee stack not ready when alarm fired");
        return;
    }
    esp_zb_lock_acquire(portMAX_DELAY);
    alarm_retry_on_cb(ALARM_ON_RETRY_COUNT);
    esp_zb_lock_release();
}

static void zb_lamp_cancel_alarm(void)
{
    if (s_alarm_timer && s_alarm_armed) {
        esp_timer_stop(s_alarm_timer);
    }
    s_alarm_armed = false;
    s_alarm_fire_us = 0;
    ESP_LOGI(TAG, "Alarm cancelled");
}

static esp_err_t zb_lamp_arm_alarm(uint32_t delay_sec)
{
    if (!s_alarm_timer) {
        return ESP_ERR_INVALID_STATE;
    }
    if (delay_sec == 0) {
        zb_lamp_cancel_alarm();
        return ESP_OK;
    }
    if (delay_sec > MAX_ALARM_SECONDS) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_alarm_armed) {
        esp_timer_stop(s_alarm_timer);
    }
    uint64_t delay_us = (uint64_t)delay_sec * 1000000ULL;
    esp_err_t err = esp_timer_start_once(s_alarm_timer, delay_us);
    if (err == ESP_OK) {
        s_alarm_fire_us = esp_timer_get_time() + (int64_t)delay_us;
        s_alarm_armed = true;
        ESP_LOGI(TAG, "Alarm armed for %" PRIu32 " seconds", delay_sec);
    } else {
        s_alarm_armed = false;
        s_alarm_fire_us = 0;
        ESP_LOGE(TAG, "Failed to start alarm timer: %s", esp_err_to_name(err));
    }
    return err;
}

static bool zb_lamp_permit_join(uint8_t duration_s)
{
    if (!s_zb_ready) {
        ESP_LOGW(TAG, "Zigbee stack not ready yet; ignoring permit join");
        return false;
    }
    esp_zb_lock_acquire(portMAX_DELAY);
    esp_err_t err = esp_zb_bdb_open_network(duration_s);
    esp_zb_lock_release();
    ESP_LOGI(TAG, "Permit join (%us): %s", duration_s, esp_err_to_name(err));
    return err == ESP_OK;
}

static void set_resp(char *resp, size_t resp_size, const char *msg)
{
    if (resp && resp_size > 0) {
        snprintf(resp, resp_size, "%s", msg);
    }
}

void zb_lamp_handle_ble_cmd(const char *cmd, char *resp, size_t resp_size)
{
    if (!cmd) {
        set_resp(resp, resp_size, "ERR EMPTY");
        return;
    }

    while (*cmd && isspace((unsigned char)*cmd)) {
        cmd++;
    }

    char clean[32];
    size_t len = strnlen(cmd, sizeof(clean) - 1);
    while (len > 0 && isspace((unsigned char)cmd[len - 1])) {
        len--;
    }
    memcpy(clean, cmd, len);
    clean[len] = '\0';

    if (len == 0) {
        set_resp(resp, resp_size, "ERR EMPTY");
        return;
    }

    ESP_LOGI(TAG, "BLE cmd: '%s'", clean);

    if (strcmp(clean, "1") == 0) {
        set_resp(resp, resp_size,
                 zb_lamp_send_onoff(ESP_ZB_ZCL_CMD_ON_OFF_ON_ID, "ON") ? "OK ON" : "ERR ZB_NOT_READY");
    } else if (strcmp(clean, "0") == 0) {
        set_resp(resp, resp_size,
                 zb_lamp_send_onoff(ESP_ZB_ZCL_CMD_ON_OFF_OFF_ID, "OFF") ? "OK OFF" : "ERR ZB_NOT_READY");
    } else if (strcasecmp(clean, "t") == 0) {
        set_resp(resp, resp_size,
                 zb_lamp_send_onoff(ESP_ZB_ZCL_CMD_ON_OFF_TOGGLE_ID, "TOGGLE") ? "OK TOGGLE" : "ERR ZB_NOT_READY");
    } else if (strcasecmp(clean, "j") == 0) {
        set_resp(resp, resp_size,
                 zb_lamp_permit_join(180) ? "OK JOIN 180s" : "ERR ZB_NOT_READY");
    } else if (strcasecmp(clean, "c") == 0) {
        zb_lamp_cancel_alarm();
        set_resp(resp, resp_size, "OK CANCEL");
    } else if (strcasecmp(clean, "s") == 0) {
        if (s_alarm_armed) {
            int64_t rem_us = s_alarm_fire_us - esp_timer_get_time();
            uint32_t rem_s = (rem_us > 0) ? (uint32_t)((rem_us + 500000LL) / 1000000LL) : 0;
            if (resp && resp_size > 0) {
                snprintf(resp, resp_size, "OK REM %" PRIu32 "s", rem_s);
            }
        } else {
            set_resp(resp, resp_size, "OK IDLE");
        }
    } else if ((clean[0] == 'A' || clean[0] == 'a') && isdigit((unsigned char)clean[1])) {
        errno = 0;
        char *endptr = NULL;
        unsigned long sec = strtoul(&clean[1], &endptr, 10);
        if (errno != 0 || *endptr != '\0' || sec > MAX_ALARM_SECONDS) {
            ESP_LOGW(TAG, "Invalid alarm seconds in '%s'", clean);
            set_resp(resp, resp_size, "ERR BAD_TIME");
            return;
        }
        esp_err_t err = zb_lamp_arm_alarm((uint32_t)sec);
        if (err == ESP_OK) {
            if (sec == 0) {
                set_resp(resp, resp_size, "OK CANCEL");
            } else if (resp && resp_size > 0) {
                snprintf(resp, resp_size, "OK ARM %lus", sec);
            }
        } else {
            set_resp(resp, resp_size, "ERR TIMER");
        }
    } else {
        ESP_LOGW(TAG, "Unknown BLE cmd: '%s'", clean);
        set_resp(resp, resp_size, "ERR UNKNOWN");
    }
}

esp_err_t zb_lamp_init(void)
{
    const esp_timer_create_args_t timer_args = {
        .callback = alarm_timer_cb,
        .name = "zb_lamp_alarm",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_alarm_timer), TAG, "esp_timer_create failed");

    esp_zb_platform_config_t config = {
        .radio_config = ESP_ZB_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_ZB_DEFAULT_HOST_CONFIG(),
    };
    ESP_RETURN_ON_ERROR(esp_zb_platform_config(&config), TAG, "esp_zb_platform_config failed");

    BaseType_t ok = xTaskCreate(esp_zb_task, "Zigbee_main", 4096, NULL, 5, NULL);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "Failed to create Zigbee_main task");
    return ESP_OK;
}
