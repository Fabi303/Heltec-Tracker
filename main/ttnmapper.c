#include "ttnmapper.h"
#include "app_config.h"
#include <string.h>
#include <esp_log.h>
#include <math.h>
#include <inttypes.h>

static const char *TAG = "TTNMAPPER";

static float last_sent_lat = 0.0f;
static float last_sent_lon = 0.0f;
static bool  has_last_sent = false;

static float distance_m(float lat1, float lon1, float lat2, float lon2) {
    float dlat = (lat2 - lat1) * 111320.0f;
    float dlon = (lon2 - lon1) * 111320.0f * cosf(lat1 * (float)M_PI / 180.0f);
    return sqrtf(dlat * dlat + dlon * dlon);
}

bool ttnmapper_should_send(const gps_data_t *gps) {
    if (!gps) return false;
    if (gps->accuracy > TTNMAPPER_MIN_HDOP) {
        ESP_LOGI(TAG, "Skip TX: HDOP %.1f > %.1f", gps->accuracy, TTNMAPPER_MIN_HDOP);
        return false;
    }
    if (!has_last_sent) return true;
    float dist = distance_m(last_sent_lat, last_sent_lon, gps->latitude, gps->longitude);
    if (dist < TTNMAPPER_MIN_DIST_M) {
        ESP_LOGI(TAG, "Skip TX: moved only %.1f m (min %.0f m)", dist, TTNMAPPER_MIN_DIST_M);
        return false;
    }
    return true;
}

void ttnmapper_record_sent(const gps_data_t *gps) {
    if (!gps) return;
    last_sent_lat = gps->latitude;
    last_sent_lon = gps->longitude;
    has_last_sent = true;
}

// Decoder contract (JS):
//   lat_enc = bytes[0..2] as uint24 big-endian → (lat_enc / 16777215.0 * 180) - 90
//   lon_enc = bytes[3..5] as uint24 big-endian → (lon_enc / 16777215.0 * 360) - 180
//   alt     = bytes[6..7] as int16 big-endian (meters)
//   hdop    = bytes[8] / 10.0
//   sats    = bytes[9]
void ttnmapper_encode_payload(gps_data_t *gps_data, uint8_t *payload, uint16_t *length) {
    if (!gps_data || !payload || !length) return;

    uint32_t lat_enc = (uint32_t)((gps_data->latitude + 90.0f) / 180.0f * 16777215.0f + 0.5f);
    payload[0] = (lat_enc >> 16) & 0xFF;
    payload[1] = (lat_enc >>  8) & 0xFF;
    payload[2] =  lat_enc        & 0xFF;

    uint32_t lon_enc = (uint32_t)((gps_data->longitude + 180.0f) / 360.0f * 16777215.0f + 0.5f);
    payload[3] = (lon_enc >> 16) & 0xFF;
    payload[4] = (lon_enc >>  8) & 0xFF;
    payload[5] =  lon_enc        & 0xFF;

    int16_t alt_int = (int16_t)gps_data->altitude;
    payload[6] = (alt_int >> 8) & 0xFF;
    payload[7] =  alt_int       & 0xFF;

    uint32_t hdop_raw = (uint32_t)(gps_data->accuracy * 10.0f + 0.5f);
    payload[8] = hdop_raw > 255 ? 255 : (uint8_t)hdop_raw;

    payload[9] = gps_data->sats_in_use;

    *length = 10;

    ESP_LOGI(TAG, "Payload: lat=%.6f lon=%.6f alt=%.1f hdop=%.1f sats=%d",
             gps_data->latitude, gps_data->longitude, gps_data->altitude,
             gps_data->accuracy, gps_data->sats_in_use);
}

void ttnmapper_payload_struct(gps_data_t *gps_data, ttnmapper_payload_t *payload) {
    if (!gps_data || !payload) return;

    payload->latitude  = (uint32_t)((gps_data->latitude  + 90.0f) / 180.0f * 16777215.0f + 0.5f);
    payload->longitude = (uint32_t)((gps_data->longitude + 180.0f) / 360.0f * 16777215.0f + 0.5f);
    payload->altitude  = (int16_t)gps_data->altitude;
    payload->accuracy  = (uint8_t)(gps_data->accuracy * 10.0f + 0.5f);
    payload->satellites = gps_data->sats_in_use;
}
