# Context — Ergonomic Workstation Monitor

Single-context glossary for the ELEE426 mini-project. Specs, docs, reviews and module names must use these terms. When this file and an ADR disagree, the ADR wins.

## System

- **Workstation monitor** — the firmware plus the Wokwi circuit that tracks desk distance, adapts the lamp, runs a focus timer and telemetry.
- **Demo profile / Normal profile** — the two timing profiles. `DEMO_MODE` only seeds the initial profile; the profile is switched at runtime by the `DEMO` / `NORMAL` / `TOGGLE` commands (which reload the active or paused Pomodoro phase to the selected profile's duration and emit `[EVT] MODE=...,TMR=...`).
- **Host suite** — the standalone C test harness that links the pure modules and drives them with simulated millisecond timestamps.
- **HAL glue** — the Arduino/STM32 layer (pin setup, ISRs, task slots, I2C/UART emission) that is not exercised by the host suite.

## States (`SystemState_t`)

- **IDLE** — user present, timer paused, adaptive lamp active.
- **WORK_FOCUS** — work countdown running; posture monitoring active.
- **POSTURE_WARNING** — distance stayed below the healthy range past the posture grace; red LED and double-beep, `prev_state` preserved.
- **BREAK_TIME** — rest countdown with a 1 Hz green blink; posture alerts ignored.
- **LOW_POWER_SLEEP** — outputs quiesced, sensor polling throttled, timer paused, `__WFI()` in `loop()`.

## Distance zones (`DistanceZone_t`)

- **TOO_CLOSE** — `< 45 cm`, starts the posture grace timer.
- **NORMAL** — `45–110 cm`, resets posture and away counters.
- **HYSTERESIS** — `111–120 cm`, neutral band; resets counters and restores `prev_state`, but does not wake sleep.
- **AWAY** — `> 120 cm` or an invalid reading streak, starts the away timer.

## Modules

- **scheduler** — cooperative fixed-period dispatcher in Rate Monotonic order, wraparound-safe.
- **sensors** — pulse-to-centimetre conversion, median-3 distance filter, 5-point lux moving average.
- **actuators** — pure lamp math (inverse map, deadband, slew) and the posture beep cadence; no HAL calls.
- **fsm** — button debounce, zone classification and the five-state machine (delegates Pomodoro phase counters to `pomodoro` and returns `FsmEvent_t` carrying `from_state`, `to_state` and `FsmCause_t` from `fsm_step` and `fsm_handle_button`).
- **pomodoro** — owns the `WORK` and `BREAK` phase state, independent remaining-second counters, drift-free 1 s tick accumulator, and runtime profile duration reload rule.
- **telemetry** — LCD/UART formatting (including `[EVT] FSM: <FROM> -> <TO> (<CAUSE>)` transition formatting), the command parser and the software 9600 RX decoder.
- **sketch** — HAL glue, ISRs and the three RMS task slots; emits serial `[EVT]` lines and refreshes the LCD directly from `FsmEvent_t` without state diffing or wake-reason inference.
- **echo capture** — the `EXTI1` + `TIM2->CNT` acquisition state machine (`echo_capture.c/.h`), driven by the sketch ISRs.

## Control vocabulary

- **Posture grace** — how long `TOO_CLOSE` must persist before `POSTURE_WARNING`.
- **Away timeout** — how long `AWAY` must persist before `LOW_POWER_SLEEP`.
- **Proximity wake** — leaving sleep because a valid reading is below `110 cm` (`FSM_CAUSE_PROXIMITY_WAKE`).
- **Button wake** — leaving sleep on a debounced button event (`FSM_CAUSE_BUTTON_WAKE`); the timer stays paused.
- **Transition event** — `FsmEvent_t` returned by `fsm_step` and `fsm_handle_button` carrying `from_state`, `to_state` and `FsmCause_t` (including same-state button actions such as `LONG_HOLD_RESET` in `IDLE` or `SHORT_PRESS_START`/`SHORT_PRESS_PAUSE` in `POSTURE_WARNING`, which trigger an LCD refresh without logging an `X -> X` line).
- **Chime** — the 400 ms confirmation tone (break start, break end, long-hold reset).
- **Double-beep** — two short pulses every 5 s during `POSTURE_WARNING`.
- **Deadband** — the ±2% target hysteresis that suppresses ADC jitter.
- **Slew** — the ±5% per control tick limit on lamp duty changes.
- **Lamp target** — the deadband-filtered duty the output slews toward.
- **Adaptive lamp** — the inverse ambient-light mapping; active in every awake state.
- **Sensor throttle** — the 1000 ms acquisition period used during sleep.

## Scheduling

- **Cooperative dispatch** — tasks run to completion in one context, in RMS order, once per due slot.
- **RMS order** — shortest period first; registration order breaks ties.
- **Hyperperiod** — the 500 ms window in which all three periods align.
- **WCET** — worst-case execution time per slot, as stated in the architecture report.
- **Blocking (`B_i`)** — the longest single dispatch pass a task can wait behind.
- **Overrun** — a slot that consumes its full period; the scheduler resyncs instead of bursting.

## Sources of truth

- `PRD.md` — the assignment. Frozen: not edited.
- `.scratch/ergonomic-workstation-monitor/spec.md` — the historical project spec. Superseded by the ADRs; not edited.
- `docs/adr/0001…0003` — decisions that are not re-litigated.
- `docs/roadmap.md` — what is being done now, deferred, and deliberately not done.
- `docs/architecture.md` — the technical report.
- `docs/wokwi_verification.md` — the end-to-end runbook and the documented claims ledger.
