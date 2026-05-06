#ifndef TTNMAPPER_H
#define TTNMAPPER_H

#include <stdint.h>
#include <stdbool.h>
#include "gps.h"

// TTNMapper payload structure
typedef struct {
    uint32_t latitude;   // Latitude in 1/10000000 degrees (fixed point)
    uint32_t longitude;  // Longitude in 1/10000000 degrees (fixed point)
    int16_t  altitude;   // Altitude in meters
    uint8_t  accuracy;   // Horizontal accuracy estimate in meters
    uint8_t  satellites; // Number of satellites
} ttnmapper_payload_t;

void ttnmapper_encode_payload(gps_data_t *gps_data, uint8_t *payload, uint16_t *length);
void ttnmapper_payload_struct(gps_data_t *gps_data, ttnmapper_payload_t *payload);

// Returns true if the fix meets HDOP and minimum-distance thresholds for transmission.
// Call ttnmapper_record_sent() after a successful send to update the reference position.
bool ttnmapper_should_send(const gps_data_t *gps);
void ttnmapper_record_sent(const gps_data_t *gps);

#endif // TTNMAPPER_H
