# 05 — Away Detection, Software Low-Power Sleep & Multi-Source Wakeup

**What to build:** Complete end-to-end presence-based sleep and wakeup behavior. When the user stays beyond `120 cm` (or triggers sustained ultrasonic timeouts) continuously for `T_AWAY_TIMEOUT` (`30 s` normal / `8 s` demo), the system enters `LOW_POWER_SLEEP`: smoothly fades the lamp to `0%`, pauses any running timer preserving remaining seconds, turns off status LEDs and buzzer, turns off LCD backlight displaying `SLEEP MODE`, throttles sensor polling cadence, and executes `__WFI()` in the FreeRTOS Idle Hook. Returning closer than `110 cm` or pressing the button wakes the system immediately into paused `IDLE` with adaptive lighting restored.

**Blocked by:** 02 — Distance Sensing, Posture Monitoring & Alert Loop, 03 — Adaptive Ambient Lighting (ADC + Slew-Rated Hardware PWM), 04 — Pomodoro Focus Timer, EXTI Button Control & Runtime Demo Toggle

**Status:** ready-for-agent

- [ ] Continuous away condition (`> 120 cm` or sustained timeouts) for `T_AWAY_TIMEOUT` transitions any awake state to `LOW_POWER_SLEEP` and emits `[EVT] ENTER_LOW_POWER` over UART
- [ ] In `LOW_POWER_SLEEP`, lamp PWM is forced to `0%`, green/red LEDs and buzzer turn off, active Pomodoro countdown pauses preserving remaining seconds, and LCD backlight turns off with `SLEEP MODE` text
- [ ] Software low-power mode reduces ultrasonic/ADC acquisition rate and calls `__WFI()` inside the FreeRTOS Idle Hook without stalling system wakeup
- [ ] Returning within `< 110 cm` or pressing the `EXTI` button wakes the system immediately into `IDLE` (paused if a focus timer was active), restores LCD backlight and adaptive lighting, and logs the wakeup event over UART
- [ ] Host behavioral tests verify away timeout counting, hysteresis reset (`110–120 cm`), sleep shutdown actions, timer preservation across sleep, and both distance and button wakeup paths

## Comments

- **2026-12-08 (Agent — handoff; tickets 01–04 resolved, ticket 05 unblocked):**
  - **Read in order:** `spec.md` → `docs/adr/0001-systick-scheduler-fallback.md` → `docs/adr/0002-exti-plus-tim2-echo-capture.md` → `docs/adr/0003-exti10-sw-uart-rx-9600.md` → `scheduler.h` → `fsm.h/.c` → `sketch.ino` → this ticket's acceptance list.
  - **Live-verified Wokwi baseline (`bcaf501`):**
    - Host tests `35/35` pass (`tests/test_baseline.c`, `test_scheduler.c`, `test_posture.c`, `test_lighting.c`, `test_pomodoro.c` via `.\build.ps1`); STM32 Blue Pill firmware builds cleanly (`36532` B Flash / `1932` B RAM).
    - Ticket 01–04 all resolved and verified live in Wokwi: RMS cooperative scheduler (`100/200/500 ms`), `EXTI1`+`TIM2` echo capture + median-3 + posture grace/alerts, 5-pt LDR + deadband + ±5%/200 ms slew PWM lamp, `EXTI12` debounced Pomodoro timer + `BREAK_TIME` 1 Hz blink, and `EXTI10` 9600-baud software UART RX (`DEMO`/`NORMAL`/`TOGGLE`).
  - **Implementation notes for Ticket 05:**
    - **No FreeRTOS Idle Hook (`ADR-0001`):** Execute `__WFI()` in `loop()` after `scheduler_update()` (SysTick wakes CPU every 1 ms; document the `ADR-0001` equivalent clearly) and throttle `Task_SensorAcquire` cadence (e.g. 1000 ms effective polling while `g_ctx.state == STATE_LOW_POWER_SLEEP`) without stalling immediate wakeup on `EXTI12` button press or `< 110 cm` distance return.
    - **Existing hooks to build on:** `SystemContext_t` already tracks `away_active` and `away_start_ms` in `fsm.c` (reset in `ZONE_NORMAL` / `ZONE_HYSTERESIS`, started in `ZONE_AWAY`), `update_adaptive_lamp()` already zeros `lamp_pwm_pct` and resets `lamp_target_init` in `STATE_LOW_POWER_SLEEP`, and `fsm_set_demo_mode()` already clamps `STATE_LOW_POWER_SLEEP`.
    - **Watch existing tests:** `test_posture.c` (`test_fsm_ignores_too_close_during_break_and_sleep`) and `test_lighting.c` (`test_fsm_ramps_lamp_smoothly_across_all_awake_states_and_zeros_in_sleep`) set `ctx.state = STATE_LOW_POWER_SLEEP` directly with `distance = 20 cm` or `70 cm` — note `test_lighting.c:93` manually sets `ctx.state = STATE_IDLE` afterward, whereas `test_posture.c:310-317` expects `20 cm` (`< 110 cm`!) while in `STATE_LOW_POWER_SLEEP` NOT to trigger posture alerts (`!red_led && !buzzer_active`) — wait: check `test_posture.c:310-315` carefully before changing `STATE_LOW_POWER_SLEEP` distance wakeup so you don't break `test_posture.c`! (In `test_posture.c:310-315`, `ctx.state = STATE_LOW_POWER_SLEEP` + `20 cm` asserts `ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state)`! Reconcile or update that baseline expectation deliberately if distance `< 110 cm` wakes from sleep.)
    - **LCD & UART:** `telemetry_format_lcd()` needs `SLEEP MODE` display handling in `STATE_LOW_POWER_SLEEP` (`lcd_backlight = false`), and `Task_ControlFSM` / `fsm` should emit `[EVT] ENTER_LOW_POWER` (and wakeup `[EVT]`). Keep `wokwi.toml` `rfc2217ServerPort = 4000` and `ADR-0003` `EXTI10` intact.
