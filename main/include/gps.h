#ifndef GPS_H
#define GPS_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    float latitude;
    float longitude;
    float altitude;
    float accuracy;
    uint8_t num_satellites;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool has_fix;
} gps_data_t;

void gps_init(void);
bool gps_read(gps_data_t *data);
void gps_deinit(void);

#endif // GPS_H
