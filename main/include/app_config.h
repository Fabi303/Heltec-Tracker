#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

// ===== Heltec Wireless Tracker Pin Configuration =====
#define LORA_CLK_PIN        9
#define LORA_MOSI_PIN       10
#define LORA_MISO_PIN       11
#define LORA_NSS_PIN        8
#define LORA_RST_PIN        12
#define LORA_DIO0_PIN       13
#define LORA_DIO1_PIN       14

// GPS (UART1) — Heltec Wireless Tracker V1.2 / ESP32-S3
// VGNSS_CTRL active-high (GPIO3=HIGH powers UC6580 + display)
#define VGNSS_CTRL_PIN      GPIO_NUM_3
#define GPS_RESET_PIN       GPIO_NUM_35   // UC6580 reset, active-low
#define GPS_RX_PIN          GPIO_NUM_33   // UC6580 TX → ESP32 RX
#define GPS_TX_PIN          GPIO_NUM_34   // UC6580 RX ← ESP32 TX
#define GPS_UART_NUM        UART_NUM_1
#define GPS_UART_SPEED      115200

// Battery ADC
#define VBAT_PIN            GPIO_NUM_1   // ADC1_CH0
#define VBAT_EN_PIN         GPIO_NUM_2   // HIGH = connect voltage divider
// Multiply (raw/4095 * 3.3) by this to get battery voltage.
// Adjust until displayed voltage matches a known reference (e.g. multimeter).
#define VBAT_CALIBRATION_FACTOR  5.19f

// Low-battery protection: shut down GPS and enter deep sleep below this voltage.
// Wakeup after this interval to re-check (e.g. while charging).
#define VBAT_LOW_THRESHOLD       3.25f       // Volts
#define VBAT_WAKEUP_INTERVAL_S   (30 * 60)  // 30 minutes

// Display (ST7735S, SPI3)
#define TFT_MOSI_PIN        42
#define TFT_SCLK_PIN        41
#define TFT_DC_PIN          40
#define TFT_RST_PIN         39
#define TFT_CS_PIN          38
#define TFT_BL_PIN          21
#define TFT_WIDTH           80
#define TFT_HEIGHT          160

// LED Status
#define STATUS_LED_PIN      18

// ===== LoRaWAN Configuration =====
// TTN European frequency band (Europe 868 MHz)
#define LORA_FREQ           868000000  // Hz
#define LORA_BANDWIDTH      125000     // Hz
#define LORA_SF             7         // Spreading Factor (7-12)
#define LORA_CR             1          // Coding Rate (1=4/5, 2=4/6, 3=4/7, 4=4/8)
#define LORA_CRC_ON         1
#define LORA_IQ_INVERT      0

// ===== TTN Credentials =====
// Replace these with your actual credentials from TTN Console
// Device EUI (MSB format, 8 bytes)
#define TTN_DEV_EUI_0       0x70
#define TTN_DEV_EUI_1       0xB3
#define TTN_DEV_EUI_2       0xD5
#define TTN_DEV_EUI_3       0x7E
#define TTN_DEV_EUI_4       0xD0
#define TTN_DEV_EUI_5       0x07
#define TTN_DEV_EUI_6       0x74
#define TTN_DEV_EUI_7       0xF1

// Application EUI / JoinEUI (MSB format, 8 bytes)
#define TTN_APP_EUI_0       0x70
#define TTN_APP_EUI_1       0xB3
#define TTN_APP_EUI_2       0xD5
#define TTN_APP_EUI_3       0x7E
#define TTN_APP_EUI_4       0xD0
#define TTN_APP_EUI_5       0x05
#define TTN_APP_EUI_6       0xCF
#define TTN_APP_EUI_7       0x9E

// Application Key (MSB format, 16 bytes)
//39 50 26 CD C9 D1 BA 82 0F 95 39 BB 1B 14 AB 03
#define TTN_APP_KEY_0       0x39
#define TTN_APP_KEY_1       0x50
#define TTN_APP_KEY_2       0x26
#define TTN_APP_KEY_3       0xcd
#define TTN_APP_KEY_4       0xc9
#define TTN_APP_KEY_5       0xd1
#define TTN_APP_KEY_6       0xba
#define TTN_APP_KEY_7       0x82
#define TTN_APP_KEY_8       0x0f
#define TTN_APP_KEY_9       0x95
#define TTN_APP_KEY_10      0x39
#define TTN_APP_KEY_11      0xbb
#define TTN_APP_KEY_12      0x1b
#define TTN_APP_KEY_13      0x14
#define TTN_APP_KEY_14      0xab
#define TTN_APP_KEY_15      0x03

// ===== TTNMapper Configuration =====
#define TTNMAPPER_PORT      10  // MQTT/HTTP port for TTNMapper
#define GPS_UPDATE_INTERVAL   2     // Seconds between GPS updates
#define LORA_SEND_INTERVAL    30    // Seconds between LoRa transmissions

#define TTNMAPPER_MIN_HDOP    2.5f  // Only send if HDOP is at or below this value
#define TTNMAPPER_MIN_DIST_M  50.0f // Only send if moved at least this many metres since last TX

// ===== Debug Configuration =====
#define LOG_LEVEL_APP       ESP_LOG_DEBUG

#endif // APP_CONFIG_H
