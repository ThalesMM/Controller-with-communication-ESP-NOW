idf_component_register(SRCS "main.c"
                        REQUIRES mpuTask espnow_comm nvs_flash esp_netif esp_event esp_wifi
                       INCLUDE_DIRS ".")
