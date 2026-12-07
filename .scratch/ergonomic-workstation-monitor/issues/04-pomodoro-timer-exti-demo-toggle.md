# 04 — Pomodoro Focus Timer, EXTI Button Control & Runtime Demo Toggle

**What to build:** Complete end-to-end Pomodoro focus timer and button interaction experience. Hardware external interrupt (`EXTI12` on `PB12`) captures button presses with 50 ms software debouncing; short press (`< 1.5 s`) starts or pauses the countdown (`IDLE` <-> `WORK_FOCUS`) while preserving remaining seconds; holding `>= 1.5 s` resets immediately upon reaching the threshold with a confirmation beep; `WORK_FOCUS` continues counting down through `POSTURE_WARNING` and transitions at zero into `BREAK_TIME` (1 Hz blinking green LED + chime) before returning to `IDLE` ready for the next cycle; and a runtime UART command switches between demo and normal durations without recompiling.

**Blocked by:** 02 — Distance Sensing, Posture Monitoring & Alert Loop

**Status:** ready-for-agent

- [ ] Pushbutton (`PB12`, internal pull-up) triggers via `EXTI` with 50 ms software debounce and minimal ISR logic
- [ ] Short press (`< 1.5 s`) toggles `IDLE` <-> `WORK_FOCUS` while preserving remaining `MM:SS` countdown; long hold (`>= 1.5 s`) triggers immediately at 1.5 s with an audible beep and reloads full focus duration in `IDLE`
- [ ] Focus countdown continues uninterrupted during `POSTURE_WARNING` and restores `WORK_FOCUS` seamlessly when posture recovers
- [ ] Work timer completion sounds an audio alert and enters `BREAK_TIME` (`25 s` / `5 s` in demo, `25 min` / `5 min` in normal) with 1 Hz green LED blinking; break completion signals and transitions back to `IDLE`
- [ ] Non-blocking UART command handling allows switching `DEMO` and `NORMAL` timing profiles at runtime alongside compile-time `DEMO_MODE` default
- [ ] Host behavioral tests verify debounce behavior, short pause/resume, immediate 1.5 s reset, break cycling, posture-warning countdown continuity, and runtime demo toggling

## Comments

- **2026-12-08 (Agent — handoff; tickets 01, 02, 03 resolved, ticket 04 unblocked):**
  - **Read in order:** `spec.md` → `docs/adr/0001-systick-scheduler-fallback.md` → `docs/adr/0002-exti-plus-tim2-echo-capture.md` → `scheduler.h` → this ticket's acceptance list.
  - **Live-verified Wokwi baseline (`f79dfa8`):**
    - Deterministic cooperative RMS scheduler (`100/200/500 ms` slots in `scheduler.c` via `millis()`) runs cleanly; host tests `28/28` pass (`tests/test_baseline.c`, `test_scheduler.c`, `test_posture.c`, `test_lighting.c`) and `.\build.ps1` builds `build/sketch.ino.bin` (`34756` B Flash / `1796` B RAM).
    - Ticket 02 (`EXTI1` on `PA1` + `TIM2->CNT` 1 MHz echo capture, median-3 filter, `T_POSTURE_GRACE` `3 s`/`10 s`, double-beep on `TIM4_CH3` `PB8`, `prev_state` restoration, `[EVT]` logs, LCD `D:XXXcm`) verified live in Wokwi (`DIST=405 -> 18 -> POSTURE_WARNING -> 87 -> IDLE`).
    - Ticket 03 (5-point LDR moving average on `PA0`, Wokwi divider polarity `low ADC = bright`, ±2% deadband, ±5%/200 ms slew on `TIM3_CH1` `PA6`, LCD `L:XXX%`) verified live in Wokwi (`PWM=5->24->100->0->39->9`).
  - **Implementation notes for Ticket 04:**
    - `PB12` (`CFG_PIN_BTN_POMODORO`) is already wired in `diagram.json` (`btn1` to GND) and initialized as `INPUT_PULLUP` in `sketch.ino`; attach `EXTI` (`CHANGE` on `PB12` with `50 ms` debounce) using STM32duino `attachInterrupt(digitalPinToInterrupt(CFG_PIN_BTN_POMODORO), ...)` (note `ADR-0002` proved `EXTI` works reliably on Wokwi Blue Pill).
    - `SystemContext_t` already has `state`, `prev_state`, `timer_remaining_sec`, `demo_mode`, and `away_active`/`away_start_ms`; extend `fsm.c` cleanly so `WORK_FOCUS` counts down every 1 s even while in `POSTURE_WARNING` (preserving `prev_state = STATE_WORK_FOCUS`), transitions to `BREAK_TIME` (`1 Hz` green LED blink + chime), and handles `DEMO`/`NORMAL` runtime toggle via non-blocking `Serial.available()`/`Serial.read()` polling in `Task_DisplayTelemetry` (or a pure-C UART command parser in `telemetry.c`).
    - Remember `POSTURE_WARNING` double-beep (`TIM4_CH3` `PB8`) vs Pomodoro/Break audio chimes share `outputs.buzzer_active` (or extend `actuators` cleanly without breaking `test_posture.c`).
