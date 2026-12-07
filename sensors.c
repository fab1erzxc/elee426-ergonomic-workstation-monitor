#include "sensors.h"
#include <stddef.h>

void sensors_init_sample(SensorData_t *out) {
    if (out == NULL) {
        return;
    }

    out->distance_cm = 0U;
    out->lux_adc = 0U;
    out->timestamp_ms = 0U;
    out->distance_valid = false;
}

void sensors_update_baseline(SensorData_t *out,
                             uint16_t raw_dist_cm,
                             bool dist_valid,
                             uint16_t raw_lux_adc,
                             uint32_t now_ms) {
    if (out == NULL) {
        return;
    }

    out->distance_cm = raw_dist_cm;
    out->distance_valid = dist_valid;
    out->lux_adc = (raw_lux_adc > ADC_MAX_VALUE) ? ADC_MAX_VALUE : raw_lux_adc;
    out->timestamp_ms = now_ms;
}
