// ---- C headers ---------------------------------------------------------------
extern "C" {
#include "lorawan.h"
#include "app_config.h"
#include "ttnmapper.h"
#include <esp_log.h>
#include <esp_timer.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <nvs.h>
}

// ---- RadioLib ----------------------------------------------------------------
#include <RadioLib.h>

static const char *TAG = "LoRaWAN";

// ---- ESP32-S3 HAL for RadioLib -----------------------------------------------
// Uses the standard esp-idf spi_master driver instead of direct register access
// (the bundled EspHal.h only works on original ESP32).

class EspHal : public RadioLibHal {
public:
    EspHal(int8_t sck, int8_t miso, int8_t mosi)
        : RadioLibHal(/*INPUT*/0x01, /*OUTPUT*/0x02,
                      /*LOW*/0, /*HIGH*/1,
                      /*RISING*/GPIO_INTR_POSEDGE, /*FALLING*/GPIO_INTR_NEGEDGE),
          _sck(sck), _miso(miso), _mosi(mosi) {}

    void init() override {
        spi_bus_config_t bus = {
            .mosi_io_num   = _mosi,
            .miso_io_num   = _miso,
            .sclk_io_num   = _sck,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = 256,
        };
        spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);

        spi_device_interface_config_t dev = {
            .mode            = 0,
            .clock_speed_hz  = 2 * 1000 * 1000,
            .spics_io_num    = -1,   // CS driven by RadioLib via GPIO
            .queue_size      = 1,
        };
        spi_bus_add_device(SPI2_HOST, &dev, &_spi);
    }

    void term() override {
        spi_bus_remove_device(_spi);
        spi_bus_free(SPI2_HOST);
    }

    void pinMode(uint32_t pin, uint32_t mode) override {
        if (pin == RADIOLIB_NC) return;
        gpio_set_direction((gpio_num_t)pin, (gpio_mode_t)mode);
    }

    void digitalWrite(uint32_t pin, uint32_t value) override {
        if (pin == RADIOLIB_NC) return;
        gpio_set_level((gpio_num_t)pin, value);
    }

    uint32_t digitalRead(uint32_t pin) override {
        if (pin == RADIOLIB_NC) return 0;
        return gpio_get_level((gpio_num_t)pin);
    }

    void attachInterrupt(uint32_t pin, void (*cb)(void), uint32_t mode) override {
        if (pin == RADIOLIB_NC) return;
        static bool isr_installed = false;
        if (!isr_installed) {
            esp_err_t err = gpio_install_isr_service(0);
            if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return;
            isr_installed = true;
        }
        gpio_set_intr_type((gpio_num_t)pin, (gpio_int_type_t)(mode & 0x7));
        gpio_isr_handler_add((gpio_num_t)pin, (void (*)(void *))cb, NULL);
    }

    void detachInterrupt(uint32_t pin) override {
        if (pin == RADIOLIB_NC) return;
        gpio_isr_handler_remove((gpio_num_t)pin);
        gpio_set_intr_type((gpio_num_t)pin, GPIO_INTR_DISABLE);
    }

    void delay(unsigned long ms) override             { vTaskDelay(pdMS_TO_TICKS(ms)); }
    void delayMicroseconds(unsigned long us) override {
        uint64_t end = (uint64_t)esp_timer_get_time() + us;
        while ((uint64_t)esp_timer_get_time() < end) {}
    }
    unsigned long millis() override { return (unsigned long)(esp_timer_get_time() / 1000ULL); }
    unsigned long micros() override { return (unsigned long)esp_timer_get_time(); }

    long pulseIn(uint32_t pin, uint32_t state, unsigned long timeout) override {
        if (pin == RADIOLIB_NC) return 0;
        unsigned long start = micros();
        while (digitalRead(pin) == state) {
            if (micros() - start > timeout) return 0;
        }
        return micros() - start;
    }

    void spiBegin()          override {}
    void spiBeginTransaction() override {}
    void spiEndTransaction() override {}
    void spiEnd()            override {}

    void spiTransfer(uint8_t *out, size_t len, uint8_t *in) override {
        spi_transaction_t t = {};
        t.length    = len * 8;
        t.tx_buffer = out;
        t.rx_buffer = in;
        spi_device_transmit(_spi, &t);
    }

private:
    int8_t            _sck, _miso, _mosi;
    spi_device_handle_t _spi = nullptr;
};

// ---- Radio setup -------------------------------------------------------------
// SX1262 pin mapping for Heltec Wireless Tracker V1.2:
//   NSS=8, DIO1(IRQ)=14, RST=12, BUSY=13
static EspHal hal(LORA_CLK_PIN, LORA_MISO_PIN, LORA_MOSI_PIN);
static SX1262 radio = new Module(&hal, LORA_NSS_PIN, LORA_DIO1_PIN, LORA_RST_PIN, LORA_DIO0_PIN);
static LoRaWANNode node(&radio, &EU868);
static bool     joined_flag = false;
static uint32_t tx_count    = 0;

// ---- NVS persistence ---------------------------------------------------------
#define NVS_NAMESPACE "lorawan"
#define NVS_KEY_NONCES  "nonces"
#define NVS_KEY_SESSION "session"

static void nvm_save_nonces(void) {
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_blob(nvs, NVS_KEY_NONCES, node.getBufferNonces(), RADIOLIB_LORAWAN_NONCES_BUF_SIZE);
    nvs_commit(nvs);
    nvs_close(nvs);
    ESP_LOGD(TAG, "Nonces saved to NVS");
}

static void nvm_save_session(void) {
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_blob(nvs, NVS_KEY_SESSION, node.getBufferSession(), RADIOLIB_LORAWAN_SESSION_BUF_SIZE);
    nvs_commit(nvs);
    nvs_close(nvs);
    ESP_LOGD(TAG, "Session saved to NVS");
}

static bool nvm_load_nonces(void) {
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) return false;
    uint8_t buf[RADIOLIB_LORAWAN_NONCES_BUF_SIZE];
    size_t len = sizeof(buf);
    esp_err_t err = nvs_get_blob(nvs, NVS_KEY_NONCES, buf, &len);
    nvs_close(nvs);
    if (err != ESP_OK) return false;
    node.setBufferNonces(buf);
    ESP_LOGI(TAG, "Nonces restored from NVS");
    return true;
}

static bool nvm_load_session(void) {
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) return false;
    uint8_t buf[RADIOLIB_LORAWAN_SESSION_BUF_SIZE];
    size_t len = sizeof(buf);
    esp_err_t err = nvs_get_blob(nvs, NVS_KEY_SESSION, buf, &len);
    nvs_close(nvs);
    if (err != ESP_OK) return false;
    node.setBufferSession(buf);
    ESP_LOGI(TAG, "Session restored from NVS");
    return true;
}

// ---- Helpers -----------------------------------------------------------------
static uint64_t make_eui(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3,
                          uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7) {
    return ((uint64_t)b0 << 56) | ((uint64_t)b1 << 48) | ((uint64_t)b2 << 40) |
           ((uint64_t)b3 << 32) | ((uint64_t)b4 << 24) | ((uint64_t)b5 << 16) |
           ((uint64_t)b6 <<  8) | (uint64_t)b7;
}

// ---- Public API --------------------------------------------------------------
extern "C" void lorawan_init(void) {
    // NVS must be initialized before any NVS calls; safe to call multiple times
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    ESP_LOGI(TAG, "Initializing SX1262");
    int16_t state = radio.begin();
    if (state != RADIOLIB_ERR_NONE) {
        ESP_LOGE(TAG, "radio.begin() failed: %d", state);
        return;
    }
    // Heltec SX1262 uses DIO2 to drive the TX/RX RF switch.
    // Without this the antenna is disconnected during TX — nothing is transmitted.
    radio.setDio2AsRfSwitch(true);
    radio.setOutputPower(22);   // max for SX1262 HP-PA
    ESP_LOGI(TAG, "SX1262 ready");
}

extern "C" void lorawan_join(void) {
    ESP_LOGI(TAG, "Starting OTAA join (EU868)");

    uint64_t joinEUI = make_eui(TTN_APP_EUI_0, TTN_APP_EUI_1, TTN_APP_EUI_2, TTN_APP_EUI_3,
                                TTN_APP_EUI_4, TTN_APP_EUI_5, TTN_APP_EUI_6, TTN_APP_EUI_7);
    uint64_t devEUI  = make_eui(TTN_DEV_EUI_0, TTN_DEV_EUI_1, TTN_DEV_EUI_2, TTN_DEV_EUI_3,
                                TTN_DEV_EUI_4, TTN_DEV_EUI_5, TTN_DEV_EUI_6, TTN_DEV_EUI_7);
    uint8_t appKey[16] = {
        TTN_APP_KEY_0,  TTN_APP_KEY_1,  TTN_APP_KEY_2,  TTN_APP_KEY_3,
        TTN_APP_KEY_4,  TTN_APP_KEY_5,  TTN_APP_KEY_6,  TTN_APP_KEY_7,
        TTN_APP_KEY_8,  TTN_APP_KEY_9,  TTN_APP_KEY_10, TTN_APP_KEY_11,
        TTN_APP_KEY_12, TTN_APP_KEY_13, TTN_APP_KEY_14, TTN_APP_KEY_15,
    };

    // LoRaWAN 1.0.x OTAA: nwkKey == appKey
    int16_t state = node.beginOTAA(joinEUI, devEUI, appKey, appKey);
    if (state != RADIOLIB_ERR_NONE) {
        ESP_LOGE(TAG, "node.beginOTAA() failed: %d", state);
        return;
    }

    // beginOTAA() clears all buffers internally, so restore AFTER it.
    nvm_load_nonces();
    nvm_load_session();

    state = node.activateOTAA();
    if (state != RADIOLIB_LORAWAN_NEW_SESSION && state != RADIOLIB_LORAWAN_SESSION_RESTORED) {
        ESP_LOGE(TAG, "OTAA join failed: %d", state);
        return;
    }

    // Persist updated nonces and session keys so the next boot uses a fresh devNonce.
    nvm_save_nonces();
    nvm_save_session();

    joined_flag = true;
    ESP_LOGI(TAG, "Joined LoRaWAN (%s)",
             state == RADIOLIB_LORAWAN_SESSION_RESTORED ? "session restored" : "new session");
}

extern "C" bool lorawan_is_joined(void) {
    return joined_flag;
}

extern "C" uint32_t lorawan_get_tx_count(void) {
    return tx_count;
}

extern "C" void lorawan_send_position(gps_data_t *gps_data) {
    if (!gps_data || !joined_flag) return;

    uint8_t  payload[10];
    uint16_t len = 0;
    ttnmapper_encode_payload(gps_data, payload, &len);

    // sendReceive transmits the uplink then opens RX1/RX2 windows.
    // Returns >= 0 on success (positive = downlink bytes received).
    int16_t state = node.sendReceive(payload, len, TTNMAPPER_PORT);
    if (state >= RADIOLIB_ERR_NONE) {
        tx_count++;
        ESP_LOGI(TAG, "Uplink sent: port=%d len=%d tx=%lu", TTNMAPPER_PORT, len, tx_count);
        nvm_save_session();
    } else {
        ESP_LOGE(TAG, "sendReceive failed: %d", state);
    }
}

extern "C" void lorawan_process(void) {
    // sendReceive() handles TX + both RX windows synchronously
}

extern "C" void lorawan_sleep(void) {
    // Cold sleep: no config retention, lowest power (~600 nA).
    // Full reboot after deep sleep wakeup re-initializes the radio anyway.
    radio.sleep(false);
    ESP_LOGI(TAG, "SX1262 in cold sleep");
}
