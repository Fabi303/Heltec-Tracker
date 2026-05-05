idf_component_register(SRCS "app_main.c" "lorawan.cpp" "gps.c" "ttnmapper.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_timer freertos lwip radiolib nvs_flash
                       PRIV_REQUIRES hal)
