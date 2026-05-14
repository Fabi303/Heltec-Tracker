#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "display.h"
#include "app_config.h"
#include <stdio.h>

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
    lcd.setBrightness(160);
    lcd.setRotation(1);          // landscape: 160 wide x 80 tall
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(0, 0);
    lcd.print("Initializing...");
}

// Landscape 160x80, font 1 = 6x8 px → 26 chars wide, 10 lines tall.
// The satellite line is colored green (fix) or red (no fix) — no separate header needed.
// Each printf must produce exactly 26 chars to avoid wrapping onto the next line.
//
// Fix layout  (lines 0-7):
//   0  Lat:  XX.XXXXXW             (26)
//   1  Lon: XXX.XXXXXW             (26)
//   2  Alt: XXXXXX m               (26, snprintf+%-26s)
//   3  GP:NN GL:NN GA:NN GB:NN     (26, in-view per constellation)
//   4  Use:NN Vis:NN HDOP:XX.X     (26, GREEN)
//   5  UTC:HH:MM:SS TX: NNs        (26, countdown to next TX attempt)
//   6  LoRa: JOINED  TX:NNNNNNNNN  (26, green=sent red=skipped)
//   7  Bat: X.XXV  NNN%            (26)
//
// No-fix layout (lines 0-7):
//   0-2  (blank — clears previous fix data)
//   3  GP:NN GL:NN GA:NN GB:NN     (26, in-view per constellation)
//   4  Vis:NN  No fix              (26, RED)
//   5  UTC:HH:MM:SS TX: NNs        (26)
//   6  LoRa: ...
//   7  Bat: ...

extern "C" void display_update(const gps_data_t *gps, bool joined, uint32_t tx_count, float vbat,
                               uint32_t tx_countdown_s, bool last_tx_sent) {
    lcd.setCursor(0, 0);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);

    if (gps->has_fix) {
        // Line 0: latitude   "Lat: " (5) + %-21.5f (21) = 26
        lcd.printf("Lat: %-21.5f\n", gps->latitude);
        // Line 1: longitude  "Lon: " (5) + %-21.5f (21) = 26
        lcd.printf("Lon: %-21.5f\n", gps->longitude);
        // Line 2: altitude — "m" right after value, rest padded to 26
        char alt_buf[27];
        snprintf(alt_buf, sizeof(alt_buf), "Alt: %.0f m", gps->altitude);
        lcd.printf("%-26s\n", alt_buf);
        // Line 3: in-view per constellation
        // "GP:NN GL:NN GA:NN GB:NN   " = (3+2)+(4+2)+(4+2)+(4+2)+3 = 26
        lcd.printf("GP:%-2d GL:%-2d GA:%-2d GB:%-2d   \n",
                   gps->view_gp, gps->view_gl, gps->view_ga, gps->view_gb);
        // Line 4: satellite totals — green = fix
        // "Use:NN Vis:NN HDOP:XX.X  " = (4+2)+(5+2)+(6+4)+3 ... verify below
        // "Use:"(4) + %-2d(2) + " Vis:"(5) + %-2d(2) + " HDOP:"(6) + %-5.1f(5) + "  "(2) = 26
        lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        lcd.printf("Use:%-2d Vis:%-2d HDOP:%-5.1f  \n",
                   gps->sats_in_use, gps->sats_in_view, gps->accuracy);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        // Line 5: UTC + TX countdown  "UTC:"(4)+"HH:MM:SS"(8)+" TX:"(4)+"%3u"(3)+"s"(1)+6sp = 26
        lcd.printf("UTC:%02d:%02d:%02d TX:%3us      \n",
                   gps->hour, gps->minute, gps->second, (unsigned int)tx_countdown_s);
    } else {
        // Lines 0-2: blank to clear any previous fix data
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
        lcd.printf("%-26s\n", "");
        // Line 3: in-view per constellation (same format as fix)
        lcd.printf("GP:%-2d GL:%-2d GA:%-2d GB:%-2d   \n",
                   gps->view_gp, gps->view_gl, gps->view_ga, gps->view_gb);
        // Line 4: total in view — red = no fix
        lcd.setTextColor(TFT_RED, TFT_BLACK);
        lcd.printf("Vis:%-2d  No fix            \n", gps->sats_in_view);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        // Line 5: UTC + TX countdown (same format as fix branch)
        lcd.printf("UTC:%02d:%02d:%02d TX:%3us      \n",
                   gps->hour, gps->minute, gps->second, (unsigned int)tx_countdown_s);
    }

    // Line 6: "LoRa: JOINED  "(14) green/yellow by join, "TX:%-9lu"(12) green/red by last TX
    if (joined) {
        lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        lcd.printf("LoRa: JOINED  ");
        lcd.setTextColor(last_tx_sent ? TFT_GREEN : TFT_RED, TFT_BLACK);
        lcd.printf("TX:%-9lu\n", tx_count);
    } else {
        lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
        lcd.printf("%-26s\n", "LoRa: JOINING...");
    }
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);

    // Line 7: battery
    uint8_t pct = 0;
    if (vbat >= 4.2f)       pct = 100;
    else if (vbat <= 3.3f)  pct = 0;
    else                    pct = (uint8_t)((vbat - 3.3f) / 0.9f * 100.0f);

    lcd.setTextColor(vbat >= 3.6f ? TFT_GREEN : TFT_RED, TFT_BLACK);
    lcd.printf("Bat: %.2fV  %3d%%        \n", vbat, pct);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
}

extern "C" void display_off(void) {
    lcd.setBrightness(0);
}

extern "C" void display_show_low_battery(float vbat) {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setCursor(4, 16);
    lcd.setTextSize(2);
    lcd.print("LOW BATTERY");
    lcd.setTextSize(1);
    lcd.setCursor(4, 44);
    lcd.printf("%.2fV -- below %.2fV", vbat, VBAT_LOW_THRESHOLD);
    lcd.setCursor(4, 60);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.print("Sleeping 30 min...");
}
