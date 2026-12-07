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
