#ifndef GPS_H
#define GPS_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    float latitude;
    float longitude;
    float altitude;
    float accuracy;       // HDOP
    uint8_t sats_in_use;  // satellites used in fix solution (GGA)
    uint8_t sats_in_view; // total satellites in view across all constellations (GSV)
    uint8_t view_gp;      // GPS in view (GPGSV)
    uint8_t view_gl;      // GLONASS in view (GLGSV)
    uint8_t view_ga;      // Galileo in view (GAGSV)
    uint8_t view_gb;      // BeiDou in view (GBGSV)
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool has_fix;
} gps_data_t;

void gps_power_on(void);
void gps_power_off(void);
void gps_init(void);
bool gps_read(gps_data_t *data);
void gps_deinit(void);

#endif // GPS_H
