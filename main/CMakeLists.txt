set(srcs "main.c"
         "gatt_svr.c"
         "zb_lamp.c")

idf_component_register(SRCS "${srcs}"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES nvs_flash esp_driver_gpio esp_driver_uart esp_timer ieee802154 bt esp_coex)
