#ifndef TYPES_H
#define TYPES_H

#include "pomodoro.h"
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

typedef enum {
    ZONE_TOO_CLOSE = 0,
    ZONE_NORMAL,
    ZONE_HYSTERESIS,
    ZONE_AWAY
} DistanceZone_t;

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
    Pomodoro_t pomodoro;
    bool posture_bad_active;
    uint32_t posture_bad_start_ms;
    uint32_t posture_alert_start_ms;
    bool away_active;
    uint32_t away_start_ms;
    bool lamp_target_init;
    uint8_t lamp_target_pct;
    uint32_t break_start_ms;
    bool chime_active;
    uint32_t chime_start_ms;
    SystemOutputs_t outputs;
} SystemContext_t;

typedef enum {
    FSM_CAUSE_NONE = 0,
    FSM_CAUSE_SHORT_PRESS_START,
    FSM_CAUSE_SHORT_PRESS_PAUSE,
    FSM_CAUSE_LONG_HOLD_RESET,
    FSM_CAUSE_POSTURE_GRACE_EXPIRED,
    FSM_CAUSE_POSTURE_RECOVERED,
    FSM_CAUSE_WORK_COMPLETED,
    FSM_CAUSE_BREAK_COMPLETED,
    FSM_CAUSE_AWAY_TIMEOUT,
    FSM_CAUSE_PROXIMITY_WAKE,
    FSM_CAUSE_BUTTON_WAKE
} FsmCause_t;

typedef struct {
    SystemState_t from_state;
    SystemState_t to_state;
    FsmCause_t cause;
} FsmEvent_t;

#ifdef __cplusplus
}
#endif

#endif /* TYPES_H */
