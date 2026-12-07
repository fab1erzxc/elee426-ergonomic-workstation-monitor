# 03 — Adaptive Ambient Lighting (ADC + Slew-Rated Hardware PWM)

**What to build:** Complete end-to-end adaptive desk lighting loop. Every 100 ms, the 12-bit ADC samples the photoresistor, smooths readings via a 5-point filter, maps ambient darkness inversely to target PWM duty cycle (`0%–100%`) with a ±2% deadband hysteresis to prevent flicker, ramps actual lamp brightness smoothly at no more than ±5% per 200 ms control tick on hardware PWM (`TIM3_CH1` white LED), and reports live lamp percentage on the LCD (`L:XXX%`) and UART telemetry (`LUX_ADC`, `PWM`).

**Blocked by:** 01 — Wokwi Circuit, FreeRTOS Skeleton & Live Heartbeat Telemetry

**Status:** resolved (2026-12-08 — verified live in Wokwi)

- [x] 12-bit `ADC1_IN0` (`PA0`) reads photoresistor analog voltage every 100 ms and smooths values with a 5-point moving average or EMA filter
- [x] Inverse brightness mapping drives `0%` PWM in bright light and `100%` PWM in darkness onto `TIM3_CH1` (`PA6`)
- [x] Target duty cycle applies a ±2% hysteresis deadband so minor ADC jitter does not fluctuate output
- [x] Slew-rate limiter changes applied PWM by at most ±5% per 200 ms control step across all awake states
- [x] LCD displays current lamp percentage (`L:XXX%`) and UART logs both `LUX_ADC` and `PWM`; host tests verify inverse mapping, deadband stability, and slew clamping

## Comments

- **2026-12-07 (Agent — Ticket 03 implemented & host-verified):**
  - **5-point LDR moving average (`sensors.h/.c`, `sketch.ino`):** Added `LuxFilter_t`, `sensors_lux_filter_init`, and `sensors_lux_filter_push` (O(1) 5-sample ring-buffer average clamped to `0..4095`). Wired into `Task_SensorAcquire` (`100 ms` slot) on `analogRead(PA0)`.
  - **Inverse brightness mapping, ±2% deadband, and ±5% slew limiter (`actuators.h/.c`, `config.h`):** Verified Wokwi `wokwi-photoresistor-sensor` divider polarity against Ticket 01's live `LUX_ADC=1001` @ 500 lux (LDR to GND, 10 kΩ pull-up to VCC: brighter room → lower ADC, darker room → higher ADC). `actuators_lux_adc_to_pwm_pct` maps `<= 60` ADC → `0%` (bright) and `>= 3950` ADC → `100%` (dark), `actuators_apply_pwm_deadband` holds within `±2%` (allowing `0%`/`100%` endpoints), and `actuators_slew_limit_pwm` clamps steps to `±5%` per `200 ms` `Task_ControlFSM` tick (`TIM3_CH1` on `PA6`).
  - **FSM integration (`fsm.c`, `types.h`):** `update_adaptive_lamp` drives adaptive PWM uniformly across all awake states (`IDLE`, `WORK_FOCUS`, `POSTURE_WARNING`, `BREAK_TIME`) and forces `0%` (resetting `lamp_target_init`) in `LOW_POWER_SLEEP`.
  - **Code-review fixes applied:** Removed duplicate `LUX_FILTER_WINDOW` macro from `config.h` (`SENSOR_LUX_WINDOW` in `sensors.h` is single source of truth), deduplicated `actuators_slew_limit_pwm`, and reset `lamp_target_init` in `STATE_LOW_POWER_SLEEP`.
  - **Verified locally (`.\build.ps1`):** Host tests pass `28/28` (`test_baseline` 4/4, `test_scheduler` 7/7, `test_posture` 10/10, `test_lighting` 7/7 under `-std=c11 -Wall -Wextra -Werror -pedantic`); STM32 Blue Pill firmware builds cleanly (`35976` B Flash / 54%, `1796` B RAM / 8%, `build/sketch.ino.bin` updated).
  - **One Wokwi verification run checklist (can be combined with Ticket 02's Wokwi run):**
    1. Default Wokwi lighting (`500 lux`, `LUX_ADC ≈ 1001`) → `PWM` ramps smoothly `0 -> 5 -> ... -> 24%`, LCD shows `L:024%`, white `led_lamp` dimly lit.
    2. Drag `ldr1` slider to dark (`0.1–1 lux`) → `LUX_ADC` rises toward `4000+`, `PWM` ramps up in `5%` steps per `200 ms` to `100%` (`L:100%`).
    3. Drag `ldr1` slider to bright (`10,000–100,000 lux`) → `LUX_ADC` drops `< 60`, `PWM` ramps down smoothly to `0%` (`L:000%`), `led_lamp` turns off.
- **2026-12-08 (User verification run — TICKET CLOSED):** Live Wokwi run confirmed `LUX_ADC=1001 → PWM=5→24`, dark `LUX_ADC=4063 → PWM=44→69→94→100` (exact 5%/200 ms slew), bright `LUX_ADC=32 → PWM=80→55→30→5→0`, mid `1560 → 39`, `399 → 9`, with LCD/lamp updates confirmed by user. **Status: resolved**.
