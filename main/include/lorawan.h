#ifndef LORAWAN_H
#define LORAWAN_H

#include <stdint.h>
#include <stdbool.h>
#include "gps.h"

void lorawan_init(void);
void lorawan_join(void);
bool     lorawan_is_joined(void);
uint32_t lorawan_get_tx_count(void);
void     lorawan_send_position(gps_data_t *gps_data);
void     lorawan_process(void);
void     lorawan_sleep(void);

#endif // LORAWAN_H
