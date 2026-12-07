# 05 — Away Detection, Software Low-Power Sleep & Multi-Source Wakeup

**What to build:** Complete end-to-end presence-based sleep and wakeup behavior. When the user stays beyond `120 cm` (or triggers sustained ultrasonic timeouts) continuously for `T_AWAY_TIMEOUT` (`30 s` normal / `8 s` demo), the system enters `LOW_POWER_SLEEP`: smoothly fades the lamp to `0%`, pauses any running timer preserving remaining seconds, turns off status LEDs and buzzer, turns off LCD backlight displaying `SLEEP MODE`, throttles sensor polling cadence, and executes `__WFI()` in the FreeRTOS Idle Hook. Returning closer than `110 cm` or pressing the button wakes the system immediately into paused `IDLE` with adaptive lighting restored.

**Blocked by:** 02 — Distance Sensing, Posture Monitoring & Alert Loop, 03 — Adaptive Ambient Lighting (ADC + Slew-Rated Hardware PWM), 04 — Pomodoro Focus Timer, EXTI Button Control & Runtime Demo Toggle

**Status:** ready-for-agent

- [ ] Continuous away condition (`> 120 cm` or sustained timeouts) for `T_AWAY_TIMEOUT` transitions any awake state to `LOW_POWER_SLEEP` and emits `[EVT] ENTER_LOW_POWER` over UART
- [ ] In `LOW_POWER_SLEEP`, lamp PWM is forced to `0%`, green/red LEDs and buzzer turn off, active Pomodoro countdown pauses preserving remaining seconds, and LCD backlight turns off with `SLEEP MODE` text
- [ ] Software low-power mode reduces ultrasonic/ADC acquisition rate and calls `__WFI()` inside the FreeRTOS Idle Hook without stalling system wakeup
- [ ] Returning within `< 110 cm` or pressing the `EXTI` button wakes the system immediately into `IDLE` (paused if a focus timer was active), restores LCD backlight and adaptive lighting, and logs the wakeup event over UART
- [ ] Host behavioral tests verify away timeout counting, hysteresis reset (`110–120 cm`), sleep shutdown actions, timer preservation across sleep, and both distance and button wakeup paths
