#ifndef FSM_H
#define FSM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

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
 */
void fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* FSM_H */
