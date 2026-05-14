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

static char nmea_work[NMEA_BUFFER_SIZE] = {0};
static char nmea_buffer[NMEA_BUFFER_SIZE] = {0};
static uint16_t nmea_index = 0;
static volatile bool sentence_ready = false;
static QueueHandle_t uart_event_queue = NULL;

// Per-constellation satellites in view from GSV, indexed GP=0 GL=1 GA=2 GB=3 GQ=4 other=5
static uint8_t gsv_per_talker[6] = {0};
static uint8_t sats_in_view = 0;

// $G?RMC,HHMMSS,A/V,lat,N/S,lon,E/W,...
static bool parse_gprmc(char *sentence, gps_data_t *data) {
    char *fields[13];
    int field_count = 0;
    char *ptr = sentence;

    ptr = strchr(ptr, ',');
    if (!ptr) return false;

    while (*ptr && field_count < 13) {
        *ptr = '\0';
        fields[field_count++] = ++ptr;
        ptr = strchr(ptr, ',');
        if (!ptr) { fields[field_count++] = ptr; break; }
    }

    if (field_count < 9) return false;

    if (fields[0] && strlen(fields[0]) >= 6) {
        int t = atoi(fields[0]);
        data->hour   = t / 10000;
        data->minute = (t / 100) % 100;
        data->second = t % 100;
    }

    if (*fields[1] != 'A') {
        data->has_fix = false;
        return false;
    }

    if (strlen(fields[2]) >= 4) {
        double lat = strtod(fields[2], NULL);
        int lat_deg = (int)(lat / 100);
        data->latitude = lat_deg + (lat - lat_deg * 100) / 60.0;
        if (*fields[3] == 'S') data->latitude = -data->latitude;
    }

    if (strlen(fields[4]) >= 5) {
        double lon = strtod(fields[4], NULL);
        int lon_deg = (int)(lon / 100);
        data->longitude = lon_deg + (lon - lon_deg * 100) / 60.0;
        if (*fields[5] == 'W') data->longitude = -data->longitude;
    }

    data->has_fix = true;
    data->accuracy = 0;
    data->altitude = 0;
    ESP_LOGD(TAG, "GPRMC: Lat=%.6f Lon=%.6f", data->latitude, data->longitude);
    return true;
}

// $G?GGA,HHMMSS,lat,N/S,lon,E/W,quality,numSV,HDOP,alt,...
static bool parse_gpgga(char *sentence, gps_data_t *data) {
    char *fields[15];
    int field_count = 0;
    char *ptr = sentence;

    ptr = strchr(ptr, ',');
    if (!ptr) return false;

    while (*ptr && field_count < 15) {
        *ptr = '\0';
        fields[field_count++] = ++ptr;
        ptr = strchr(ptr, ',');
        if (!ptr) { fields[field_count++] = ptr; break; }
    }

    if (field_count < 9) return false;

    // Time is available even without fix
    if (fields[0] && strlen(fields[0]) >= 6) {
        int t = atoi(fields[0]);
        data->hour   = t / 10000;
        data->minute = (t / 100) % 100;
        data->second = t % 100;
    }

    // Per-constellation view counts are always current from GSV
    data->sats_in_view = sats_in_view;
    data->view_gp = gsv_per_talker[0];
    data->view_gl = gsv_per_talker[1];
    data->view_ga = gsv_per_talker[2];
    data->view_gb = gsv_per_talker[3];

    if (atoi(fields[5]) < 1) {
        data->sats_in_use = 0;
        data->has_fix = false;
        return false;
    }

    data->sats_in_use = atoi(fields[6]);

    if (strlen(fields[1]) >= 4) {
        double lat = strtod(fields[1], NULL);
        int lat_deg = (int)(lat / 100);
        data->latitude = lat_deg + (lat - lat_deg * 100) / 60.0;
        if (*fields[2] == 'S') data->latitude = -data->latitude;
    }

    if (strlen(fields[3]) >= 5) {
        double lon = strtod(fields[3], NULL);
        int lon_deg = (int)(lon / 100);
        data->longitude = lon_deg + (lon - lon_deg * 100) / 60.0;
        if (*fields[4] == 'W') data->longitude = -data->longitude;
    }

    if (fields[7] && strlen(fields[7]) > 0)
        data->accuracy = (float)strtod(fields[7], NULL);

    if (strlen(fields[8]) > 0)
        data->altitude = (float)strtod(fields[8], NULL);

    data->has_fix = true;
    ESP_LOGD(TAG, "GPGGA: Lat=%.6f Lon=%.6f Use=%d View=%d Alt=%.1f",
             data->latitude, data->longitude, data->sats_in_use, data->sats_in_view, data->altitude);
    return true;
}

// $G?GSV,numMsg,msgNum,numSV,...  — parsed immediately, not buffered
static void parse_gsv(const char *sentence) {
    const char *ptr = strchr(sentence, ',');  // past sentence ID
    if (!ptr) return;
    ptr = strchr(ptr + 1, ',');               // past numMsg
    if (!ptr) return;
    int msgNum = atoi(ptr + 1);
    ptr = strchr(ptr + 1, ',');               // past msgNum
    if (!ptr) return;
    uint8_t numSV = (uint8_t)atoi(ptr + 1);

    if (msgNum != 1) return;  // numSV is identical in every message of a set

    int idx;
    if      (sentence[1]=='G' && sentence[2]=='P') idx = 0;
    else if (sentence[1]=='G' && sentence[2]=='L') idx = 1;
    else if (sentence[1]=='G' && sentence[2]=='A') idx = 2;
    else if (sentence[1]=='G' && sentence[2]=='B') idx = 3;
    else if (sentence[1]=='G' && sentence[2]=='Q') idx = 4;
    else                                           idx = 5;

    gsv_per_talker[idx] = numSV;
    uint8_t total = 0;
    for (int i = 0; i < 6; i++) total += gsv_per_talker[i];
    sats_in_view = total;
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

                    for (int i = 0; i < event.size; i++) {
                        char c = dtmp[i];

                        if (c == '$') {
                            nmea_index = 0;
                            nmea_work[nmea_index++] = c;
                        } else if (c == '\n') {
                            if (nmea_index > 0) {
                                nmea_work[nmea_index] = '\0';
                                if (strstr(nmea_work, "GSV,")) {
                                    parse_gsv(nmea_work);
                                } else if (strstr(nmea_work, "RMC,") || strstr(nmea_work, "GGA,")) {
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

void gps_power_on(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << VGNSS_CTRL_PIN) | (1ULL << GPS_RESET_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    gpio_set_level(VGNSS_CTRL_PIN, 1);
    gpio_set_level(GPS_RESET_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(GPS_RESET_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGI(TAG, "GPS powered on");
}

void gps_init(void) {
    ESP_LOGI(TAG, "Initializing GPS (UART%d, %d baud)", GPS_UART_NUM, GPS_UART_SPEED);

    gps_power_on();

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
    if (!data || !sentence_ready) return false;
    sentence_ready = false;
    ESP_LOGI(TAG, "%s", nmea_buffer);

    if (strstr(nmea_buffer, "RMC,")) {
        parse_gprmc(nmea_buffer, data);
    } else if (strstr(nmea_buffer, "GGA,")) {
        parse_gpgga(nmea_buffer, data);
    } else {
        return false;
    }

    return true;
}

void gps_power_off(void) {
    uart_driver_delete(GPS_UART_NUM);
    gpio_set_level(VGNSS_CTRL_PIN, 0);
    ESP_LOGI(TAG, "GPS powered off");
}

void gps_deinit(void) {
    uart_driver_delete(GPS_UART_NUM);
    ESP_LOGI(TAG, "GPS UART driver deleted");
}
