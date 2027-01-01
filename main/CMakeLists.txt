idf_component_register(
    SRCS "main.c" "imu.c" "ota.c" "radio.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES 
        esp_driver_spi
        esp_timer
        esp_wifi
        esp_netif
        esp_event
        nvs_flash
        esp_http_server
        app_update
        esp_driver_gpio 
)
