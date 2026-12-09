#ifndef FSM_H
#define FSM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_SHORT_PRESS,
    BTN_EVENT_LONG_HOLD
} ButtonEvent_t;

typedef struct {
    bool raw_pressed;
    bool stable_pressed;
    bool edge_pending;
    bool long_fired;
    bool short_queued;
    bool long_queued;
    uint32_t last_edge_ms;
    uint32_t press_start_ms;
} ButtonDebouncer_t;

/**
 * Initialize a pushbutton debouncer in the released state.
 */
void button_init(ButtonDebouncer_t *btn);

/**
 * Record a raw button edge inside EXTI ISR (< 0.1 ms, non-blocking).
 */
void button_isr_edge(ButtonDebouncer_t *btn, bool raw_pressed, uint32_t now_ms);

/**
 * Settle pending debounce edges and return any newly triggered press event.
 */
ButtonEvent_t button_poll(ButtonDebouncer_t *btn, uint32_t now_ms);

/**
 * Classify a filtered distance reading into its ergonomic zone.
 */
DistanceZone_t fsm_classify_distance(uint16_t distance_cm, bool distance_valid);

/**
 * Initialize the finite-state machine context into STATE_IDLE.
 */
void fsm_init(SystemContext_t *ctx, bool demo_mode);

/**
 * Evaluate one deterministic control step over sensor inputs at timestamp now_ms.
 * Returns the resulting transition event (cause == FSM_CAUSE_NONE if unchanged).
 */
FsmEvent_t fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms);

/**
 * Apply a debounced pushbutton event (short start/pause or long 1.5s reset).
 * Returns the resulting transition/action event (cause == FSM_CAUSE_NONE if ignored).
 */
FsmEvent_t fsm_handle_button(SystemContext_t *ctx, ButtonEvent_t event, uint32_t now_ms);

/**
 * Switch between DEMO (true) and NORMAL (false) timing profiles at runtime.
 * Returns true if the active profile changed, false otherwise.
 */
bool fsm_set_demo_mode(SystemContext_t *ctx, bool demo_mode);

#ifdef __cplusplus
}
#endif

#endif /* FSM_H */
