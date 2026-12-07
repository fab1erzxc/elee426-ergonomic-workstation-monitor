# 03 — Adaptive Ambient Lighting (ADC + Slew-Rated Hardware PWM)

**What to build:** Complete end-to-end adaptive desk lighting loop. Every 100 ms, the 12-bit ADC samples the photoresistor, smooths readings via a 5-point filter, maps ambient darkness inversely to target PWM duty cycle (`0%–100%`) with a ±2% deadband hysteresis to prevent flicker, ramps actual lamp brightness smoothly at no more than ±5% per 200 ms control tick on hardware PWM (`TIM3_CH1` white LED), and reports live lamp percentage on the LCD (`L:XXX%`) and UART telemetry (`LUX_ADC`, `PWM`).

**Blocked by:** 01 — Wokwi Circuit, FreeRTOS Skeleton & Live Heartbeat Telemetry

**Status:** ready-for-agent

- [ ] 12-bit `ADC1_IN0` (`PA0`) reads photoresistor analog voltage every 100 ms and smooths values with a 5-point moving average or EMA filter
- [ ] Inverse brightness mapping drives `0%` PWM in bright light and `100%` PWM in darkness onto `TIM3_CH1` (`PA6`)
- [ ] Target duty cycle applies a ±2% hysteresis deadband so minor ADC jitter does not fluctuate output
- [ ] Slew-rate limiter changes applied PWM by at most ±5% per 200 ms control step across all awake states
- [ ] LCD displays current lamp percentage (`L:XXX%`) and UART logs both `LUX_ADC` and `PWM`; host tests verify inverse mapping, deadband stability, and slew clamping
