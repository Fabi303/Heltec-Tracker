#include <stdio.h>
#include <string.h>
#include <esp_log.h>
#include <esp_sleep.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include "app_config.h"
#include "lorawan.h"
#include "gps.h"
#include "ttnmapper.h"
#include "display.h"
#include "battery.h"

static const char *TAG = "TTNMAPPER";

// Task handles
static TaskHandle_t gps_task_handle = NULL;
static TaskHandle_t lorawan_task_handle = NULL;

// Shared data
static gps_data_t current_gps_data = {0};
static bool gps_ready = false;

// Shared TX state (written by lorawan_task, read by gps_task)
static volatile TickType_t next_tx_at_tick = 0;
static volatile bool last_tx_was_sent = false;

#define LED_BRIGHTNESS  12   // 0-255, ~5% — adjust to taste

static void led_init(void) {
    ledc_timer_config_t t = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num       = LEDC_TIMER_0,
        .freq_hz         = 5000,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&t);

    ledc_channel_config_t ch = {
        .gpio_num   = STATUS_LED_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER_0,
        .duty       = 0,
        .hpoint     = 0,
    };
    ledc_channel_config(&ch);
}

static void led_set(bool on) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, on ? LED_BRIGHTNESS : 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void led_blink(int count, int delay_ms) {
    for (int i = 0; i < count; i++) {
        led_set(true);
        vTaskDelay(pdMS_TO_TICKS(delay_ms / 2));
        led_set(false);
        vTaskDelay(pdMS_TO_TICKS(delay_ms / 2));
    }
}

void gps_task(void *param) {
    ESP_LOGI(TAG, "Starting GPS task");
    battery_init();

    float vbat_boot = battery_read_voltage();
    if (vbat_boot < VBAT_LOW_THRESHOLD) {
        ESP_LOGW(TAG, "Battery low at boot (%.2fV) — not starting", vbat_boot);
        gps_power_on();
        display_init();
        display_show_low_battery(vbat_boot);
        vTaskDelay(pdMS_TO_TICKS(3000));
        display_off();
        gps_power_off();
        esp_sleep_enable_timer_wakeup((uint64_t)VBAT_WAKEUP_INTERVAL_S * 1000000ULL);
        esp_deep_sleep_start();
    }

    gps_init();
    display_init();

    while (1) {
        gps_read(&current_gps_data);
        if (current_gps_data.has_fix) {
            ESP_LOGI(TAG, "GPS Fix: Lat=%.6f, Lon=%.6f, Alt=%.1f, Use=%d Vis=%d",
                     current_gps_data.latitude,
                     current_gps_data.longitude,
                     current_gps_data.altitude,
                     current_gps_data.sats_in_use,
                     current_gps_data.sats_in_view);
            gps_ready = true;
            led_blink(1, 200);
        } else {
            ESP_LOGI(TAG, "GPS no Fix: Vis=%d", current_gps_data.sats_in_view);
            gps_ready = false;
            led_blink(2, 200);
        }
        TickType_t now  = xTaskGetTickCount();
        TickType_t next = next_tx_at_tick;
        uint32_t countdown = (next > now) ? (uint32_t)((next - now) / pdMS_TO_TICKS(1000)) : 0;

        float vbat = battery_read_voltage();
        if (vbat < VBAT_LOW_THRESHOLD) {
            ESP_LOGW(TAG, "Battery low (%.2fV < %.2fV) — shutting down", vbat, VBAT_LOW_THRESHOLD);
            display_show_low_battery(vbat);
            vTaskDelay(pdMS_TO_TICKS(3000));
            display_off();
            lorawan_sleep();
            gps_power_off();
            esp_sleep_enable_timer_wakeup((uint64_t)VBAT_WAKEUP_INTERVAL_S * 1000000ULL);
            esp_deep_sleep_start();
        }

        display_update(&current_gps_data, lorawan_is_joined(), lorawan_get_tx_count(),
                       vbat, countdown, (bool)last_tx_was_sent);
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
        bool sent = false;
        if (lorawan_is_joined() && gps_ready && current_gps_data.has_fix
                && ttnmapper_should_send(&current_gps_data)) {
            ESP_LOGI(TAG, "Sending position data (TX #%lu)", tx_counter++);
            lorawan_send_position(&current_gps_data);
            ttnmapper_record_sent(&current_gps_data);
            led_blink(2, 150);  // Double blink for transmission
            sent = true;
        }
        last_tx_was_sent = sent;

        // Process LoRa events
        lorawan_process();

        next_tx_at_tick = xTaskGetTickCount() + pdMS_TO_TICKS(LORA_SEND_INTERVAL * 1000);
        vTaskDelay(pdMS_TO_TICKS(LORA_SEND_INTERVAL * 1000));
    }
}

void app_main(void) {
    esp_log_level_set(TAG, LOG_LEVEL_APP);
    
    ESP_LOGI(TAG, "=== Heltec Wireless Tracker TTNMapper Node ===");
    ESP_LOGI(TAG, "IDF Version: %s", esp_get_idf_version());
    
    led_init();
    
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
