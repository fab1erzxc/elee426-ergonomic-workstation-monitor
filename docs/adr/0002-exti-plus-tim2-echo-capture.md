# EXTI1 + TIM2 1 MHz counter for HC-SR04 echo capture in Wokwi

Status: accepted (2026-12-08)

Ticket 02 originally configured `TIM2_CH2` hardware Input Capture on `PA1` (`TIMER_INPUT_CAPTURE_RISING` with polarity toggle). A live instrumented Wokwi probe on `board-stm32-bluepill` proved that `TIM2` input capture does not fire in the emulator:

```text
[BOOT] us-probe sw_high=1 sw_fall=1 sw_us=23532 cap_ready=0 cap_us=0 cap_irq=0 ovf_irq=0 tim_cnt=30426 tim_sr=0x0 tim_ccer=0x10 tim_dier=0x5
```

Even though `us1` generated a valid 23,532 µs echo pulse on `PA1` (`sw_high=1 sw_fall=1`), `TIM2->CNT` counted cleanly at 1 MHz (`30426`), `CC2E` was armed (`CCER=0x10`), and `CC2IE` was enabled (`DIER=0x5`), `TIM2->SR` remained `0x0` with zero capture interrupts (`cap_irq=0`).

## Decision

Keep `TIM2` running as a 1 MHz (`1 µs/tick`, `ARR = 0xFFFF`) hardware timebase and attach a non-blocking `CHANGE` external interrupt (`EXTI1`) on `PA1` (`isr_echo_exti`) that timestamps rising and falling echo edges directly from `TIM2->CNT` (with `isr_echo_overflow` guarding against > 65 ms wraparound).

## Consequences

- Preserves non-blocking acquisition (only the 12 µs `PA4` trigger pulse in `Task_SensorAcquire`) and hardware `TIM2` microsecond resolution, consistent with `PRD.md` line 35 (`GPIO Out + Timer/EXTI`).
- Avoids blocking `pulseIn()` inside the 100 ms RMS slot.
- Documented alongside `docs/adr/0001-systick-scheduler-fallback.md` as an observed Wokwi `board-stm32-bluepill` peripheral-emulation limitation for the ELEE426 final report.
