#include "sensors.h"
#include "config.h"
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

#define US_TIMEOUT_SENTINEL 0xFFFFU

static uint16_t median3_u16(uint16_t a, uint16_t b, uint16_t c) {
    if (a > b) {
        uint16_t tmp = a;
        a = b;
        b = tmp;
    }
    if (b > c) {
        b = c;
    }
    return (a > b) ? a : b;
}

void sensors_filter_init(DistanceFilter_t *filter) {
    if (filter == NULL) {
        return;
    }

    for (uint8_t i = 0U; i < SENSOR_MEDIAN_WINDOW; i++) {
        filter->samples[i] = US_TIMEOUT_SENTINEL;
    }
    filter->index = 0U;
    filter->count = 0U;
}

static uint16_t clamp_adc(uint16_t raw_lux_adc) {
    return (raw_lux_adc > ADC_MAX_VALUE) ? ADC_MAX_VALUE : raw_lux_adc;
}

void sensors_lux_filter_init(LuxFilter_t *filter) {
    if (filter == NULL) {
        return;
    }

    for (uint8_t i = 0U; i < SENSOR_LUX_WINDOW; i++) {
        filter->samples[i] = 0U;
    }
    filter->sum = 0U;
    filter->index = 0U;
    filter->count = 0U;
}

uint16_t sensors_lux_filter_push(LuxFilter_t *filter, uint16_t raw_lux_adc) {
    uint16_t clamped = clamp_adc(raw_lux_adc);
    if (filter == NULL) {
        return clamped;
    }

    if (filter->count < SENSOR_LUX_WINDOW) {
        filter->count++;
    } else {
        filter->sum -= filter->samples[filter->index];
    }

    filter->samples[filter->index] = clamped;
    filter->sum += clamped;
    filter->index = (uint8_t)((filter->index + 1U) % SENSOR_LUX_WINDOW);

    return (uint16_t)(filter->sum / filter->count);
}

bool sensors_pulse_us_to_cm(uint32_t pulse_us, uint16_t *dist_cm_out) {
    if (dist_cm_out == NULL || pulse_us < US_ECHO_MIN_US || pulse_us > US_ECHO_MAX_US) {
        return false;
    }

    *dist_cm_out = (uint16_t)(pulse_us / US_US_PER_CM);
    return true;
}

void sensors_update(SensorData_t *out,
                    DistanceFilter_t *filter,
                    uint16_t raw_dist_cm,
                    bool raw_dist_valid,
                    uint16_t raw_lux_adc,
                    uint32_t now_ms) {
    if (out == NULL || filter == NULL) {
        return;
    }

    uint16_t encoded = US_TIMEOUT_SENTINEL;
    if (raw_dist_valid) {
        encoded = (raw_dist_cm >= US_TIMEOUT_SENTINEL) ? (US_TIMEOUT_SENTINEL - 1U) : raw_dist_cm;
    }

    filter->samples[filter->index] = encoded;
    filter->index = (uint8_t)((filter->index + 1U) % SENSOR_MEDIAN_WINDOW);
    if (filter->count < SENSOR_MEDIAN_WINDOW) {
        filter->count++;
    }

    uint16_t filtered = US_TIMEOUT_SENTINEL;
    if (filter->count == 1U) {
        filtered = filter->samples[0];
    } else if (filter->count == 2U) {
        uint16_t a = filter->samples[0];
        uint16_t b = filter->samples[1];
        if (a == US_TIMEOUT_SENTINEL) {
            filtered = b;
        } else {
            filtered = a;
        }
    } else {
        filtered = median3_u16(filter->samples[0], filter->samples[1], filter->samples[2]);
    }

    bool valid = (filtered != US_TIMEOUT_SENTINEL);
    sensors_update_baseline(out, valid ? filtered : 0U, valid, raw_lux_adc, now_ms);
}

void sensors_update_sleep(SensorData_t *out,
                          DistanceFilter_t *filter,
                          uint16_t raw_dist_cm,
                          bool raw_dist_valid,
                          uint16_t raw_lux_adc,
                          uint32_t now_ms) {
    sensors_filter_init(filter);
    sensors_update(out, filter, raw_dist_cm, raw_dist_valid, raw_lux_adc, now_ms);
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
    out->lux_adc = clamp_adc(raw_lux_adc);
    out->timestamp_ms = now_ms;
}
