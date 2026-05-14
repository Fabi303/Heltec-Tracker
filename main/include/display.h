#ifndef DISPLAY_H
#define DISPLAY_H

#include "gps.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void display_init(void);
void display_update(const gps_data_t *gps, bool joined, uint32_t tx_count, float vbat,
                    uint32_t tx_countdown_s, bool last_tx_sent);
void display_show_low_battery(float vbat);
void display_off(void);

#ifdef __cplusplus
}
#endif

#endif // DISPLAY_H
