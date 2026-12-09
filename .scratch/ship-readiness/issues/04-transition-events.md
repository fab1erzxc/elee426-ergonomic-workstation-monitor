# 04 — Transition events instead of state diffing

**What to build:** The state machine reports every transition together with its cause. The glue stops comparing state before and after each step and stops inferring the wake reason from the button event; the serial event lines and the immediate LCD refresh follow the reported transition. A proximity wake and a button wake are distinguishable in the log by construction, not by guessing.

**Blocked by:** 02 — Pomodoro module owns work and break counters.

**Status:** resolved (2026-12-09)

- [x] Both entry points — the periodic step and the button event — return a transition event carrying from-state, to-state and cause.
- [x] Causes distinguish at least: short press start/pause, long-hold reset, posture grace expiry, posture recovery, work → break, break → idle, away → sleep, proximity wake, button wake.
- [x] The serial event lines and the immediate LCD refresh are sourced from the event, not from a state comparison.
- [x] The serial format is `[EVT] FSM: FROM -> TO (CAUSE)` on a state change; `[EVT] ENTER_LOW_POWER` and `[EVT] WAKEUP: BUTTON|PROXIMITY` are retained and emitted from the same event; `[EVT] BTN:` is retained for button actions. No `X -> X` line is printed.
- [x] A button action that leaves the state unchanged — long-hold reset already in IDLE, short press in POSTURE_WARNING — still produces an event carrying its cause, so the LCD refresh keys on the cause rather than on the button event.
- [x] The test seams are the periodic step, the button entry point and the event formatter; the HAL glue gains no new seam.
- [x] The wake reason is never inferred from the button event.
- [x] Host tests assert the event and its cause, including both wake paths.
- [x] All five acceptance scenarios behave as before (verified in host tests & STM32 build; live Wokwi check in ticket 06); the state diagram, the runbook and the glossary are updated.

## Comments

- **2026-12-09 (Agent):**
  - Added `FsmCause_t` (`FSM_CAUSE_NONE`, `SHORT_PRESS_START`, `SHORT_PRESS_PAUSE`, `LONG_HOLD_RESET`, `POSTURE_GRACE_EXPIRED`, `POSTURE_RECOVERED`, `WORK_COMPLETED`, `BREAK_COMPLETED`, `AWAY_TIMEOUT`, `PROXIMITY_WAKE`, `BUTTON_WAKE`) and extended `FsmEvent_t` with `cause` in `types.h`.
  - Updated `fsm_step` and `fsm_handle_button` in `fsm.h` / `fsm.c` to return `FsmEvent_t` (including same-state button actions `LONG_HOLD_RESET` in `IDLE` and `SHORT_PRESS_START`/`PAUSE` in `POSTURE_WARNING`, and ensuring at most one transition per `fsm_step` so `WORK_COMPLETED` / `BREAK_COMPLETED` and `AWAY_TIMEOUT` do not clobber each other).
  - Added `telemetry_format_fsm_event` in `telemetry.h` / `telemetry.c` formatting `[EVT] FSM: <FROM> -> <TO> (<CAUSE>)` on state changes and suppressing `X -> X` / `FSM_CAUSE_NONE` output.
  - Updated `sketch.ino` (`hal_emit_fsm_event`, `Task_ControlFSM`) to emit `[EVT] FSM:`, `[EVT] ENTER_LOW_POWER`, `[EVT] WAKEUP: BUTTON|PROXIMITY`, and immediate LCD refreshes directly from `FsmEvent_t` without state diffing or inferring wake reason from `btn_evt`.
  - Updated `docs/fsm_diagram.mmd`, `docs/wokwi_verification.md`, `CONTEXT.md`, `docs/architecture.md`, `docs/roadmap.md`, `docs/defense_guide.md`, and `README.md`.
  - Verified `49/49` host tests (`test_baseline` 5, `test_scheduler` 7, `test_posture` 13, `test_lighting` 7, `test_pomodoro` 11, `test_sleep` 6) and STM32 build (`37792` B Flash / `57%`, `1952` B RAM / `9%`). (Live Wokwi runbook check remains part of ticket 06.)
