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
