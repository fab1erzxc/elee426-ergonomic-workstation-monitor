#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ADC_MAX_VALUE        4095U
#define SENSOR_MEDIAN_WINDOW 3U

typedef struct {
    uint16_t samples[SENSOR_MEDIAN_WINDOW];
    uint8_t index;
    uint8_t count;
} DistanceFilter_t;

/**
 * Initialize a SensorData_t struct with safe baseline defaults.
 */
void sensors_init_sample(SensorData_t *out);

/**
 * Initialize a 3-sample median filter for ultrasonic distance readings.
 */
void sensors_filter_init(DistanceFilter_t *filter);

/**
 * Convert an echo pulse width in microseconds to centimeters.
 * Returns false if pulse_us is outside valid ultrasonic measurement bounds.
 */
bool sensors_pulse_us_to_cm(uint32_t pulse_us, uint16_t *dist_cm_out);

/**
 * Push a raw distance reading (or timeout when raw_dist_valid is false)
 * through the median-3 filter and update out with clamped 12-bit ADC lux.
 */
void sensors_update(SensorData_t *out,
                    DistanceFilter_t *filter,
                    uint16_t raw_dist_cm,
                    bool raw_dist_valid,
                    uint16_t raw_lux_adc,
                    uint32_t now_ms);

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
