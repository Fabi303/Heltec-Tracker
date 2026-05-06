idf_component_register(SRCS "app_main.c" "lorawan.cpp" "gps.c" "ttnmapper.c" "display.cpp" "battery.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_timer freertos lwip radiolib nvs_flash LovyanGFX esp_adc
                       PRIV_REQUIRES hal)
