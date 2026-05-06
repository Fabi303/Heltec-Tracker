#include "battery.h"
#include "app_config.h"
#include <esp_adc/adc_oneshot.h>
#include <driver/gpio.h>
#include <rom/ets_sys.h>

static adc_oneshot_unit_handle_t adc_handle = NULL;

void battery_init(void) {
    gpio_config_t io = {
        .pin_bit_mask  = (1ULL << VBAT_EN_PIN),
        .mode          = GPIO_MODE_OUTPUT,
        .pull_up_en    = GPIO_PULLUP_DISABLE,
        .pull_down_en  = GPIO_PULLDOWN_DISABLE,
        .intr_type     = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);
    gpio_set_level(VBAT_EN_PIN, 0);

    adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = ADC_UNIT_1 };
    adc_oneshot_new_unit(&unit_cfg, &adc_handle);

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten    = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel(adc_handle, ADC_CHANNEL_0, &chan_cfg);
}

float battery_read_voltage(void) {
    gpio_set_level(VBAT_EN_PIN, 1);
    ets_delay_us(10);
    int raw = 0;
    adc_oneshot_read(adc_handle, ADC_CHANNEL_0, &raw);
    gpio_set_level(VBAT_EN_PIN, 0);
    // 100Ω/390Ω divider, calibrated multiplier from reference design
    return (raw / 4095.0f) * 3.3f * 5.05f;
}
