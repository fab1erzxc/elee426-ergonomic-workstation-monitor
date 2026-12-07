#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    STATE_IDLE = 0,
    STATE_WORK_FOCUS,
    STATE_POSTURE_WARNING,
    STATE_BREAK_TIME,
    STATE_LOW_POWER_SLEEP
} SystemState_t;

typedef struct {
    uint16_t distance_cm;
    uint16_t lux_adc;
    uint32_t timestamp_ms;
    bool distance_valid;
} SensorData_t;

typedef struct {
    uint8_t lamp_pwm_pct;
    bool green_led;
    bool red_led;
    bool buzzer_active;
    bool lcd_backlight;
} SystemOutputs_t;

typedef struct {
    SystemState_t state;
    SystemState_t prev_state;
    uint32_t timer_remaining_sec;
    bool demo_mode;
    SystemOutputs_t outputs;
} SystemContext_t;

typedef struct {
    uint32_t timestamp_ms;
    SystemState_t from_state;
    SystemState_t to_state;
    char tag[32];
} FsmEvent_t;

#ifdef __cplusplus
}
#endif

#endif /* TYPES_H */
