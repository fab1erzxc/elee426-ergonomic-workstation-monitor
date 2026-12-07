#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ADC_MAX_VALUE 4095U

/**
 * Initialize a SensorData_t struct with safe baseline defaults.
 */
void sensors_init_sample(SensorData_t *out);

/**
 * Store a baseline sensor reading snapshot, clamping ADC to 12-bit bounds.
 */
void sensors_update_baseline(SensorData_t *out,
                             uint16_t raw_dist_cm,
                             bool dist_valid,
                             uint16_t raw_lux_adc,
                             uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SENSORS_H */
