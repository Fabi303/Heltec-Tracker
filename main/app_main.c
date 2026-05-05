#include <stdio.h>
#include <string.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include "app_config.h"
#include "lorawan.h"
#include "gps.h"
#include "ttnmapper.h"

static const char *TAG = "TTNMAPPER";

// Task handles
static TaskHandle_t gps_task_handle = NULL;
static TaskHandle_t lorawan_task_handle = NULL;

// Shared data
static gps_data_t current_gps_data = {0};
static bool gps_ready = false;

void led_blink(int count, int delay_ms) {
    for (int i = 0; i < count; i++) {
        gpio_set_level(STATUS_LED_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(delay_ms / 2));
        gpio_set_level(STATUS_LED_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(delay_ms / 2));
    }
}

void gps_task(void *param) {
    ESP_LOGI(TAG, "Starting GPS task");
    gps_init();
    
    while (1) {
        if (gps_read(&current_gps_data)) {
            ESP_LOGI(TAG, "GPS Fix: Lat=%.6f, Lon=%.6f, Alt=%.1f, Sats=%d",
                     current_gps_data.latitude,
                     current_gps_data.longitude,
                     current_gps_data.altitude,
                     current_gps_data.num_satellites);
            gps_ready = true;
            led_blink(1, 200);  // Single blink for GPS fix
        }
        else{
            ESP_LOGI(TAG, "GPS no Fix: Sats=%d",
                     current_gps_data.num_satellites);
                     gps_ready = false;
            led_blink(2,200);
        }
        vTaskDelay(pdMS_TO_TICKS(GPS_UPDATE_INTERVAL * 1000));
    }
}

void lorawan_task(void *param) {
    ESP_LOGI(TAG, "Starting LoRaWAN task");
    lorawan_init();
    
    // Wait a bit for initialization
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // Join TTN (OTAA - Over-The-Air Activation)
    ESP_LOGI(TAG, "Attempting LoRaWAN join...");
    lorawan_join();
    
    // Wait for join
    uint32_t join_timeout = 0;
    while (!lorawan_is_joined() && join_timeout < 60) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        join_timeout++;
    }
    
    if (lorawan_is_joined()) {
        ESP_LOGI(TAG, "Successfully joined LoRaWAN network");
        led_blink(3, 200);  // Triple blink for join success
    } else {
        ESP_LOGE(TAG, "Failed to join LoRaWAN network");
        led_blink(5, 100);  // Five quick blinks for error
    }
    
    // Main transmission loop
    uint32_t tx_counter = 0;
    while (1) {
        if (lorawan_is_joined() && gps_ready && current_gps_data.has_fix) {
            ESP_LOGI(TAG, "Sending position data (TX #%lu)", tx_counter++);
            lorawan_send_position(&current_gps_data);
            led_blink(2, 150);  // Double blink for transmission
        }
        
        // Process LoRa events
        lorawan_process();
        
        vTaskDelay(pdMS_TO_TICKS(LORA_SEND_INTERVAL * 1000));
    }
}

void app_main(void) {
    esp_log_level_set(TAG, LOG_LEVEL_APP);
    
    ESP_LOGI(TAG, "=== Heltec Wireless Tracker TTNMapper Node ===");
    ESP_LOGI(TAG, "IDF Version: %s", esp_get_idf_version());
    
    // Initialize GPIO for status LED
    gpio_config_t gpio_conf = {
        .pin_bit_mask = (1ULL << STATUS_LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&gpio_conf);
    gpio_set_level(STATUS_LED_PIN, 0);
    
    // Create GPS task
    xTaskCreatePinnedToCore(
        gps_task,
        "gps_task",
        4096,
        NULL,
        2,
        &gps_task_handle,
        0
    );
    
    // Create LoRaWAN task
    xTaskCreatePinnedToCore(
        lorawan_task,
        "lorawan_task",
        8192,
        NULL,
        1,
        &lorawan_task_handle,
        1
    );
    
    // Keep the main task alive
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
