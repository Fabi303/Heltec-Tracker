#include "gps.h"
#include "app_config.h"
#include <driver/uart.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <string.h>
#include <stdlib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

static const char *TAG = "GPS";

#define GPS_RX_BUFFER_SIZE 1024
#define NMEA_BUFFER_SIZE 256

static char nmea_work[NMEA_BUFFER_SIZE] = {0};     // filled by UART task
static char nmea_buffer[NMEA_BUFFER_SIZE] = {0};   // snapshot for gps_read()
static uint16_t nmea_index = 0;
static volatile bool sentence_ready = false;
static QueueHandle_t uart_event_queue = NULL;

// Simple NMEA GPRMC parser
// Example: $GPRMC,123519,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A
static bool parse_gprmc(char *sentence, gps_data_t *data) {
    char *fields[13];
    int field_count = 0;
    char *ptr = sentence;
    
    // Skip $GPRMC
    ptr = strchr(ptr, ',');
    if (!ptr) return false;
    
    // Parse comma-separated fields
    while (*ptr && field_count < 13) {
        *ptr = '\0';
        fields[field_count++] = ++ptr;
        ptr = strchr(ptr, ',');
        if (!ptr) {
            fields[field_count++] = ptr;
            break;
        }
    }
    
    if (field_count < 9) return false;
    
    // Field 1: UTC time (HHMMSS.SS)
    if (fields[0] && strlen(fields[0]) >= 6) {
        int t = atoi(fields[0]);
        data->hour   = t / 10000;
        data->minute = (t / 100) % 100;
        data->second = t % 100;
    }

    // Field 2: Status (A = valid, V = void)
    if (*fields[1] != 'A') {
        ESP_LOGD(TAG, "GPRMC: Invalid fix");
        return false;
    }
    
    // Field 3: Latitude (ddmm.mmmm)
    if (strlen(fields[2]) >= 4) {
        double lat = strtod(fields[2], NULL);
        int lat_deg = (int)(lat / 100);
        double lat_min = lat - (lat_deg * 100);
        data->latitude = lat_deg + (lat_min / 60.0);
        
        if (*fields[3] == 'S') {
            data->latitude = -data->latitude;
        }
    }
    
    // Field 5: Longitude (dddmm.mmmm)
    if (strlen(fields[4]) >= 5) {
        double lon = strtod(fields[4], NULL);
        int lon_deg = (int)(lon / 100);
        double lon_min = lon - (lon_deg * 100);
        data->longitude = lon_deg + (lon_min / 60.0);
        
        if (*fields[5] == 'W') {
            data->longitude = -data->longitude;
        }
    }
    
    data->has_fix = true;
    data->accuracy = 0;  // GPRMC doesn't provide accuracy
    data->altitude = 0;  // GPRMC doesn't provide altitude
    
    ESP_LOGD(TAG, "GPRMC parsed: Lat=%.6f, Lon=%.6f", data->latitude, data->longitude);
    return true;
}

// Simple NMEA GPGGA parser
// Example: $GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
static bool parse_gpgga(char *sentence, gps_data_t *data) {
    char *fields[15];
    int field_count = 0;
    char *ptr = sentence;
    
    // Skip $GPGGA
    ptr = strchr(ptr, ',');
    if (!ptr) return false;
    
    // Parse comma-separated fields
    while (*ptr && field_count < 15) {
        *ptr = '\0';
        fields[field_count++] = ++ptr;
        ptr = strchr(ptr, ',');
        if (!ptr) {
            fields[field_count++] = ptr;
            break;
        }
    }
    
    if (field_count < 9) return false;

    // Field 1: UTC time (HHMMSS.SS)
    if (fields[0] && strlen(fields[0]) >= 6) {
        int t = atoi(fields[0]);
        data->hour   = t / 10000;
        data->minute = (t / 100) % 100;
        data->second = t % 100;
    }

    // Field 6: Fix quality (0=invalid, 1=GPS, 2=DGPS)
    if (atoi(fields[5]) < 1) return false;

    // Field 2: Latitude (ddmm.mmmm)
    if (strlen(fields[1]) >= 4) {
        double lat = strtod(fields[1], NULL);
        int lat_deg = (int)(lat / 100);
        data->latitude = lat_deg + (lat - lat_deg * 100) / 60.0;
        if (*fields[2] == 'S') data->latitude = -data->latitude;
    }

    // Field 4: Longitude (dddmm.mmmm)
    if (strlen(fields[3]) >= 5) {
        double lon = strtod(fields[3], NULL);
        int lon_deg = (int)(lon / 100);
        data->longitude = lon_deg + (lon - lon_deg * 100) / 60.0;
        if (*fields[4] == 'W') data->longitude = -data->longitude;
    }

    // Field 7: Number of satellites
    data->num_satellites = atoi(fields[6]);

    // Field 8: HDOP
    if (fields[7] && strlen(fields[7]) > 0) {
        data->accuracy = (float)strtod(fields[7], NULL);
    }

    // Field 9: Altitude
    if (strlen(fields[8]) > 0) {
        data->altitude = (float)strtod(fields[8], NULL);
    }

    data->has_fix = true;
    ESP_LOGD(TAG, "GPGGA: Lat=%.6f Lon=%.6f Sats=%d Alt=%.1f",
             data->latitude, data->longitude, data->num_satellites, data->altitude);
    return true;
}

static void uart_event_task(void *pvParameters) {
    uart_event_t event;
    uint8_t dtmp[GPS_RX_BUFFER_SIZE];

    while (1) {
        if (xQueueReceive(uart_event_queue, (void *)&event, portMAX_DELAY)) {
            bzero(dtmp, GPS_RX_BUFFER_SIZE);

            switch (event.type) {
                case UART_DATA:
                    uart_read_bytes(GPS_UART_NUM, dtmp, event.size, pdMS_TO_TICKS(10));
                    
                    // Process GPS data character by character
                    for (int i = 0; i < event.size; i++) {
                        char c = dtmp[i];

                        if (c == '$') {
                            // Start of new sentence
                            nmea_index = 0;
                            nmea_work[nmea_index++] = c;
                        } else if (c == '\n') {
                            if (nmea_index > 0) {
                                nmea_work[nmea_index] = '\0';
                                if (strstr(nmea_work, "RMC,") || strstr(nmea_work, "GGA,")) {
                                    memcpy(nmea_buffer, nmea_work, nmea_index + 1);
                                    sentence_ready = true;
                                }
                            }
                            nmea_index = 0;
                        } else if (nmea_index < NMEA_BUFFER_SIZE - 1) {
                            nmea_work[nmea_index++] = c;
                        }
                    }
                    break;
                    
                case UART_FIFO_OVF:
                case UART_BUFFER_FULL:
                    uart_flush_input(GPS_UART_NUM);
                    xQueueReset(uart_event_queue);
                    break;
                    
                default:
                    break;
            }
        }
    }
}

void gps_init(void) {
    ESP_LOGI(TAG, "Initializing GPS (UART%d, %d baud)", GPS_UART_NUM, GPS_UART_SPEED);

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << VGNSS_CTRL_PIN) | (1ULL << GPS_RESET_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    // Power on: VGNSS_CTRL active-high on V1.1+ (GPIO3=HIGH enables UC6580 + display)
    gpio_set_level(VGNSS_CTRL_PIN, 1);
    // Assert reset while power ramps up, then release
    gpio_set_level(GPS_RESET_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(GPS_RESET_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(500));

    uart_config_t uart_config = {
        .baud_rate  = GPS_UART_SPEED,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    uart_param_config(GPS_UART_NUM, &uart_config);
    uart_set_pin(GPS_UART_NUM, GPS_TX_PIN, GPS_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(GPS_UART_NUM, GPS_RX_BUFFER_SIZE, 0, 10, &uart_event_queue, 0);
    if (!uart_event_queue) {
        ESP_LOGE(TAG, "UART driver install failed");
        return;
    }

    xTaskCreate(uart_event_task, "gps_uart_event_task", 4096, NULL, 12, NULL);
    ESP_LOGI(TAG, "GPS initialized");
}

bool gps_read(gps_data_t *data) {
    if (!data || !sentence_ready) {
        return false;
    }
    sentence_ready = false;
    ESP_LOGI(TAG,"%s",nmea_buffer);

    // Match by sentence type only — covers all talker IDs ($GP, $GN, $GL, $GA, $GB...)
    if (strstr(nmea_buffer, "RMC,")) {
        return parse_gprmc(nmea_buffer, data);
    } else if (strstr(nmea_buffer, "GGA,")) {
        return parse_gpgga(nmea_buffer, data);
    }
    
    return false;
}

void gps_deinit(void) {
    uart_driver_delete(GPS_UART_NUM);
    ESP_LOGI(TAG, "GPS UART driver deleted");
}
