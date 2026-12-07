# 02 — Distance Sensing, Posture Monitoring & Alert Loop

**What to build:** Complete end-to-end posture monitoring loop. Every 100 ms, the ultrasonic sensor measures user distance non-blockingly via hardware timer Input Capture, filters isolated spikes and echo timeouts with a 3-sample median filter, classifies the reading into distance zones (`< 45 cm`, `45–110 cm`, `110–120 cm` neutral hysteresis, `> 120 cm` / timeout streak), waits out `T_POSTURE_GRACE` (`10 s` normal / `3 s` demo) before alerting, switches LEDs and emits a double-beep every 5 seconds on the hardware PWM buzzer during `POSTURE_WARNING`, updates LCD distance (`D:XXXcm`) and UART `[EVT]` transition logs, and restores `prev_state` once the user returns to normal range.

**Blocked by:** 01 — Wokwi Circuit, FreeRTOS Skeleton & Live Heartbeat Telemetry

**Status:** ready-for-agent

- [ ] Ultrasonic echo pulse width is captured non-blockingly via hardware timer Input Capture (`TIM2_CH2` on `PA1`) with only a 10 us trigger pulse (`PA4`)
- [ ] Median-3 filter rejects single outlier spikes and isolated echo timeouts; sustained timeouts map to the away condition
- [ ] Distance `45–110 cm` and neutral hysteresis `110–120 cm` reset grace/away counters and keep the green LED lit
- [ ] Continuous distance `< 45 cm` exceeding `T_POSTURE_GRACE` saves `prev_state` and transitions `IDLE` or `WORK_FOCUS` to `POSTURE_WARNING`, lighting the red LED, turning off the green LED, sounding a short double-beep every 5 s via `TIM4_CH3` PWM (`PB8`), and logging `[EVT]` over UART
- [ ] Posture alert does not trigger during `BREAK_TIME` or `LOW_POWER_SLEEP`; returning to `45–120 cm` restores `prev_state` cleanly
- [ ] LCD displays updated distance `D:XXXcm` and state tag; host behavioral tests verify filtering, hysteresis, grace timing, 5 s beep cadence, and state restoration

## Comments

- **2026-12-07 (Agent — handoff; ticket 01 resolved, this ticket unblocked):** Dependency on ticket 01 is `resolved` (verified live in Wokwi, see its closing comment). Read in order: `spec.md` → `docs/adr/0001-systick-scheduler-fallback.md` → `scheduler.h` contract → this ticket's acceptance list.
  **Live-verified Wokwi facts (rely on them, do not re-prove):** Serial polled TX 115200 works (`$serialMonitor` wired `A9`/`A10`); `Wire` + `LiquidCrystal_I2C` at `0x27` (`PB6`/`PB7`) works; `analogRead(PA0)` 12-bit works (idle sim lighting ≈ 1001); HardwareTimer PWM works without hangs (`TIM3_CH1` `PA6` lamp, `TIM4_CH3` `PB8` buzzer, both armed at 0% duty); `millis()`/SysTick is drift-free at 1 ms; the `loop()`-driven `scheduler_update` RMS slots (100/200/500 ms) ran stable through an 8 s observation.
  **Where things stand (`a8b9bf1`):** `sensors_update_baseline(&g_sensors, 0U, false, …)` currently publishes `DIST=0, distance_valid=false` — the ultrasonic path is exactly this ticket's scope. `SensorData_t` already carries `distance_cm` / `distance_valid` fields. Zone classification, grace counters, `POSTURE_WARNING` and `prev_state` restoration belong in `fsm.c` per the spec transition table; LCD (`D:XXXcm`) and `[EVT]` formats come from `telemetry.c` (`Task_ControlFSM` already calls `hal_render_lcd(..., &g_lcdCache)` immediately on state changes, and `scheduler_add` enforces RMS sorting + `uint32_t` wraparound safety).
  **Hardware notes:** HC-SR04 is already wired in `diagram.json` (`us1`: `TRIG→A4`, `ECHO→A1`); trigger = 10 µs `digitalWrite` pulse on `PA4` (the only allowed blocking delay per spec); echo capture = `TIM2_CH2` input capture on `PA1` via `HardwareTimer` (non-blocking — never `pulseIn`). The 100 ms slot (`Task_SensorAcquire`) is where acquisition lands.
  **Process:** TDD at the pure-C seams (median-3 filter, zone classification, grace timing — all host-testable with simulated timestamps, extend `tests/`); build via `.\build.ps1`; one decisive Wokwi run at the end against the acceptance list.
