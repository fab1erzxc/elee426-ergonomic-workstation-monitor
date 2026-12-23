# 01: Fix FSM break-to-sleep timer reset and 110 cm wakeup boundary

**What to build:** Ensure stepping away during a break and waking from low-power sleep reloads a full work-session duration instead of leftover break seconds, and align the proximity wakeup boundary (`<= 110 cm`) with the documented `45–110 cm` normal sitting zone—without changing any other FSM state, timer, or output behavior.

**Blocked by:** None (can start immediately)

**Status:** ready-for-agent

## Allowed Scope
- Modify **only**: `fsm.c`, `tests/test_sleep.c`.
- Do **not** change `config.h` constants (`DIST_NORMAL_MAX_CM` stays `110U`), `types.h`, or any unrelated FSM transition.

## Detailed Instructions
1. In `fsm.c` inside `is_proximity_wakeup()`: change `sensors->distance_cm < DIST_NORMAL_MAX_CM` to `sensors->distance_cm <= DIST_NORMAL_MAX_CM`.
2. In `fsm.c` inside `enter_low_power_sleep()`: **before** overwriting `ctx->state = STATE_LOW_POWER_SLEEP`, add:
   ```c
   if (ctx->state == STATE_BREAK_TIME) {
       ctx->timer_remaining_sec = default_work_duration(ctx->demo_mode);
   }
   ```
   Do **not** touch `ctx->timer_remaining_sec` when entering sleep from `STATE_IDLE`, `STATE_WORK_FOCUS`, or `STATE_POSTURE_WARNING`.
3. In `tests/test_sleep.c`:
   - Update the existing `110U` assertion in `test_fsm_away_hysteresis_and_proximity_wakeup_to_paused_idle` (which previously asserted `STATE_LOW_POWER_SLEEP`) so it asserts `111U` and `115U` stay asleep, while `110U` wakes cleanly into paused `STATE_IDLE`.
   - Assert in `test_fsm_away_timeout_transitions_any_awake_state_to_sleep` (or a new focused test) that `BREAK_TIME -> LOW_POWER_SLEEP` resets `timer_remaining_sec` to `WORK_DURATION_NORMAL_SEC` (`1500`) in normal mode and `WORK_DURATION_DEMO_SEC` (`25`) in demo mode, and stays paused upon wakeup.

## Acceptance Criteria
- [ ] Entering low-power sleep from `STATE_BREAK_TIME` resets `timer_remaining_sec` to the active mode's default work duration (`25 s` demo / `25 min` normal).
- [ ] Entering low-power sleep from `STATE_IDLE`, `STATE_WORK_FOCUS`, or `STATE_POSTURE_WARNING` still preserves remaining seconds untouched.
- [ ] Proximity wakeup from `STATE_LOW_POWER_SLEEP` triggers at `<= 110 cm` when `distance_valid == true`, while `111 cm`, `115 cm`, and invalid readings keep the system asleep.
- [ ] `make -C tests test` compiles cleanly and all tests pass.
- [ ] `git diff fsm.c` is strictly the 4 changed lines above (minimal diff).
