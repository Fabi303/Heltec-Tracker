#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "display.h"
#include "app_config.h"

// ---- LovyanGFX panel config for Heltec Wireless Tracker V1.2 ST7735S ---------
class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7735S _panel;
    lgfx::Bus_SPI       _bus;
    lgfx::Light_PWM     _light;
public:
    LGFX() {
        {
            auto cfg = _bus.config();
            cfg.spi_host    = SPI3_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 27000000;
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = true;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk    = TFT_SCLK_PIN;
            cfg.pin_mosi    = TFT_MOSI_PIN;
            cfg.pin_miso    = -1;
            cfg.pin_dc      = TFT_DC_PIN;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs        = TFT_CS_PIN;
            cfg.pin_rst       = TFT_RST_PIN;
            cfg.pin_busy      = -1;
            cfg.memory_width  = 132;
            cfg.memory_height = 162;
            cfg.panel_width   = TFT_WIDTH;
            cfg.panel_height  = TFT_HEIGHT;
            cfg.offset_x      = 26;
            cfg.offset_y      = 1;
            cfg.readable      = false;
            cfg.invert        = true;
            cfg.rgb_order     = false;
            cfg.dlen_16bit    = false;
            cfg.bus_shared    = false;
            _panel.config(cfg);
        }
        {
            auto cfg = _light.config();
            cfg.pin_bl      = TFT_BL_PIN;
            cfg.invert      = false;
            cfg.freq        = 44100;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }
};

static LGFX lcd;

extern "C" void display_init(void) {
    lcd.init();
    lcd.setBrightness(160);      // ~63% — adjust 0-255 to taste
    lcd.setRotation(1);          // landscape: 160 wide x 80 tall
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(0, 0);
    lcd.print("Initializing...");
}

// Landscape 160x80, font 1 = 6x8 px → 26 chars wide, 10 lines tall
extern "C" void display_update(const gps_data_t *gps, bool joined, uint32_t tx_count, float vbat) {
    lcd.setCursor(0, 0);
    lcd.setTextSize(1);

    if (gps->has_fix) {
        lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        lcd.printf("%-26s\n", "      GPS FIX");
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.printf("Lat: %-21.5f\n", gps->latitude);
        lcd.printf("Lon: %-21.5f\n", gps->longitude);
        lcd.printf("Alt: %-18.0f m\n", gps->altitude);
        lcd.printf("Sats: %-3d  HDOP: %-10.1f\n", gps->num_satellites, gps->accuracy);
        lcd.printf("UTC:  %02d:%02d:%02d          \n", gps->hour, gps->minute, gps->second);
    } else {
        lcd.setTextColor(TFT_RED, TFT_BLACK);
        lcd.printf("%-26s\n", "       NO FIX");
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.printf("Sats: %-20d\n", gps->num_satellites);
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
    }

    // LoRaWAN status
    if (joined) {
        lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        lcd.printf("LoRa: JOINED  TX:%-9lu\n", tx_count);
    } else {
        lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
        lcd.printf("%-26s\n", "LoRa: JOINING...");
    }

    // Battery
    uint8_t pct = 0;
    if (vbat >= 4.2f)       pct = 100;
    else if (vbat <= 3.3f)  pct = 0;
    else                    pct = (uint8_t)((vbat - 3.3f) / 0.9f * 100.0f);

    lcd.setTextColor(vbat >= 3.6f ? TFT_GREEN : TFT_RED, TFT_BLACK);
    lcd.printf("Bat: %.2fV  %3d%%        \n", vbat, pct);

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
}
