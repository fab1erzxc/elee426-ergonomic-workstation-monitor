# 04 — Pomodoro Focus Timer, EXTI Button Control & Runtime Demo Toggle

**What to build:** Complete end-to-end Pomodoro focus timer and button interaction experience. Hardware external interrupt (`EXTI12` on `PB12`) captures button presses with 50 ms software debouncing; short press (`< 1.5 s`) starts or pauses the countdown (`IDLE` <-> `WORK_FOCUS`) while preserving remaining seconds; holding `>= 1.5 s` resets immediately upon reaching the threshold with a confirmation beep; `WORK_FOCUS` continues counting down through `POSTURE_WARNING` and transitions at zero into `BREAK_TIME` (1 Hz blinking green LED + chime) before returning to `IDLE` ready for the next cycle; and a runtime UART command switches between demo and normal durations without recompiling.

**Blocked by:** 02 — Distance Sensing, Posture Monitoring & Alert Loop

**Status:** resolved (2026-12-08 — verified live in Wokwi)

- [x] Pushbutton (`PB12`, internal pull-up) triggers via `EXTI` with 50 ms software debounce and minimal ISR logic
- [x] Short press (`< 1.5 s`) toggles `IDLE` <-> `WORK_FOCUS` while preserving remaining `MM:SS` countdown; long hold (`>= 1.5 s`) triggers immediately at 1.5 s with an audible beep and reloads full focus duration in `IDLE`
- [x] Focus countdown continues uninterrupted during `POSTURE_WARNING` and restores `WORK_FOCUS` seamlessly when posture recovers
- [x] Work timer completion sounds an audio alert and enters `BREAK_TIME` (`25 s` / `5 s` in demo, `25 min` / `5 min` in normal) with 1 Hz green LED blinking; break completion signals and transitions back to `IDLE`
- [x] Non-blocking UART command handling allows switching `DEMO` and `NORMAL` timing profiles at runtime alongside compile-time `DEMO_MODE` default
- [x] Host behavioral tests verify debounce behavior, short pause/resume, immediate 1.5 s reset, break cycling, posture-warning countdown continuity, and runtime demo toggling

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
- **2026-12-08 (Agent — Ticket 04 implemented, code-reviewed, & host-verified):**
  - **EXTI12 button debouncer (`fsm.h/.c`, `sketch.ino`, `config.h`):** Added `ButtonDebouncer_t`, `button_init`, `button_isr_edge`, and `button_poll` (`BTN_DEBOUNCE_MS = 50U`, `BTN_LONG_HOLD_MS = 1500U`). `isr_button_exti` on `PB12` (`CHANGE`, `INPUT_PULLUP`) timestamps edges in ISR and `Task_ControlFSM` polls under `noInterrupts()`/`interrupts()`.
  - **Pomodoro countdown, break cycle & chimes (`fsm.h/.c`, `types.h`):** Added `fsm_handle_button`, 1 s countdown tick (`WORK_FOCUS`, uninterrupted during `POSTURE_WARNING` with `prev_state == STATE_WORK_FOCUS`, and `BREAK_TIME`), `CHIME_DURATION_MS = 400U` audio alerts on long-hold reset / work completion / break completion, and 1 Hz green LED blink (`500 ms` ON / `500 ms` OFF) in `BREAK_TIME`.
  - **Runtime UART `DEMO`/`NORMAL`/`TOGGLE` switching (`telemetry.h/.c`, `fsm.h/.c`, `sketch.ino`):** Added non-blocking `UartCmdParser_t` (`telemetry_uart_cmd_init`, `telemetry_uart_cmd_feed_char`) polled up to 64 bytes/tick in `Task_DisplayTelemetry` and `fsm_set_demo_mode`.
  - **Two-axis code review fixes applied:** Fixed release-debounce race in `button_poll` (`!btn->edge_pending` guard so a release < 1.5 s polled within 50 ms cannot misfire `LONG_HOLD`), preserved paused remaining seconds in `IDLE` across `fsm_set_demo_mode` (`DEMO -> NORMAL`) while clamping `LOW_POWER_SLEEP`/active states, extracted shared debounce/timer helpers, and renamed parser API to `telemetry_uart_cmd_*`.
  - **Verified locally (`.\build.ps1`):** Host tests pass `34/34` (`test_baseline` 4/4, `test_scheduler` 7/7, `test_posture` 10/10, `test_lighting` 7/7, `test_pomodoro` 6/6 under `-std=c11 -Wall -Wextra -Werror -pedantic`); STM32 Blue Pill firmware builds cleanly (`36032` B Flash / 54%, `1856` B RAM / 9%, `build/sketch.ino.bin` updated).
  - **Wokwi verification checklist:**
    1. Boot in `DEMO` (`IDLE 00:25`) -> short press `btn1` -> `[EVT] BTN: SHORT_PRESS`, `[EVT] FSM: IDLE -> WORK_FOCUS`, countdown runs `00:25 -> 00:24 -> ...`.
    2. Short press mid-countdown -> pauses back to `IDLE` preserving `MM:SS`; short press again -> resumes from paused seconds.
    3. While in `WORK_FOCUS`, slide `us1` < 45 cm for 3 s -> `POSTURE_WARNING` (`POSTURE!`), verify `MM:SS` keeps counting down; slide `us1` back to 70 cm -> restores `WORK_FOCUS` seamlessly.
    4. Let `WORK_FOCUS` reach `00:00` -> chime + `BREAK_TIME` (`00:05`, green LED blinks 1 Hz) -> chime + `IDLE 00:25`.
    5. Start `WORK_FOCUS`, hold `btn1` >= 1.5 s -> immediate beep + `[EVT] BTN: LONG_HOLD (reset)` + `IDLE 00:25`.
    6. Send `NORMAL` in Serial Monitor -> `[EVT] MODE=NORMAL`, LCD shows `25:00`; send `DEMO` -> `[EVT] MODE=DEMO`, LCD shows `00:25`.
- **2026-12-08 (User verification run — TICKET CLOSED):**
  - Live Wokwi runs verified:
    - `EXTI12` (`PB12`) short press (`IDLE <-> WORK_FOCUS`, preserving `TMR=24`, `TMR=3`) and immediate `1.5 s` long-hold reset (`[EVT] BTN: LONG_HOLD (reset)`, `WORK_FOCUS -> IDLE`, `TMR=25`).
    - Countdown continuity through posture alert (`WORK_FOCUS` `TMR=14` → `POSTURE_WARNING` `TMR=13 -> 12` → `WORK_FOCUS` `TMR=11`).
    - Full Pomodoro break cycle (`WORK_FOCUS` `25 -> 1` → `BREAK_TIME` `5 -> 1` with 1 Hz green LED blink → `IDLE` `25`).
    - Live Wokwi probe revealed `$serialMonitor:TX` drives `PA10` at `9600` baud (`104 µs/bit`) while `USART1->SR` keeps `RXNE=0`; added `SwUartRx_t` (`EXTI10` + `micros()` 9600-baud decoder, `docs/adr/0003-exti10-sw-uart-rx-9600.md`) and user confirmed live `NORMAL`/`DEMO` switching in VS Code Wokwi terminal.
  - Host tests pass `35/35` (`.\build.ps1`), STM32 firmware builds cleanly (`36532` B Flash / 55%, `1932` B RAM / 9%). **Status: resolved**.
