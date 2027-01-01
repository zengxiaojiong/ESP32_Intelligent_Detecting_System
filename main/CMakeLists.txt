idf_component_register(SRCS "main.c" "onenet.c"
                    INCLUDE_DIRS "."
                    REQUIRES BSP esp-mqtt mbedtls esp_wifi esp_event nvs_flash esp_netif)
