# 03: Harden STM32 echo ISR, timer allocation, and stale firmware comments

**What to build:** Eliminate the `TIM2->CNT` / `TIM_SR_UIF` cross-ISR race on ultrasonic echo capture, guard `HardwareTimer` allocations against `nullptr`, enforce the truncated-length check when emitting UART telemetry, document the `noInterrupts()` ISR-sharing invariant, and update stale pin/task comments to match `ADR-0002` and `ADR-0003`—without altering normal Wokwi runtime behavior.

**Blocked by:** 02: Harden UART command parser, SW UART RX, and telemetry formatting

**Status:** ready-for-agent

## Allowed Scope
- Modify **only**: `sketch.ino`, `config.h`.
- Do **not** change pin numbers, PWM frequencies (`1000 Hz` / `2000 Hz`), `TIM2` prescaler (`1 MHz`) or overflow (`0x10000UL`), `delayMicroseconds(12)`, or remove `EXTI1` / `EXTI10` / `EXTI12`.
- Do **not** add `for (;;)` loops inside ISRs or any blocking waits.

## Detailed Instructions
1. In `sketch.ino`, above `g_btnDebouncer` / `g_swUartRx`, add a short comment documenting that both structs are mutated inside EXTI ISRs and accessed from task context strictly inside `noInterrupts()`/`interrupts()` critical sections.
2. In `sketch.ino` inside `isr_echo_exti()`:
   - Immediately after reading `uint16_t cnt = (uint16_t)TIM2->CNT;`, check if `(TIM2->SR & TIM_SR_UIF) != 0U`.
   - Only if set: clear `TIM2->SR = (uint32_t)(~TIM_SR_UIF);`, re-read `cnt = (uint16_t)TIM2->CNT;`, and if `g_echoState == ECHO_CAP_WAIT_FALLING`, increment `g_echoOverflows` (and abort to `ECHO_CAP_IDLE` if `> 1U`).
   - Do **not** alter the rest of the rising/falling edge logic.
3. In `sketch.ino` inside `hal_init_gpio_and_buses()`:
   - Allocate `g_lampTimer`, `g_buzzerTimer`, `g_echoTimer`, and check all three for `nullptr` **before** calling any method on them. If any is `nullptr`, `Serial.println("[ERR] HardwareTimer allocation failed");` and halt safely (`for (;;) {}`).
   - After `attachInterrupt` for `CFG_PIN_US_ECHO`, call `NVIC_SetPriority(TIM2_IRQn, 1U);` and `NVIC_SetPriority(EXTI1_IRQn, 1U);` so `TIM2` and `EXTI1` cannot preempt each other.
4. In `sketch.ino` inside `Task_DisplayTelemetry()`:
   - Change `if (len > 0)` to `if (len > 0 && (size_t)len < sizeof(uart_buf))`.
5. Update stale comments only (no logic change):
   - `config.h`: `CFG_PIN_US_ECHO` -> `/* EXTI1 (CHANGE) + TIM2->CNT (1 MHz) Echo Capture (ADR-0002) */`; `CFG_PIN_UART_TX` -> `/* USART1_TX: Serial Monitor RX (115200 8N1) */`; `CFG_PIN_UART_RX` -> `/* USART1_RX / EXTI10 9600-baud SW RX fallback (ADR-0003) */`.
   - `sketch.ino` docblock on `Task_SensorAcquire`: update `TIM2_CH2 echo capture` -> `EXTI1 + TIM2->CNT echo capture (ADR-0002)` and `10 us trigger` -> `12 us trigger`.

## Acceptance Criteria
- [ ] `isr_echo_exti` resolves pending `TIM_SR_UIF` only when set (zero behavior change on normal non-wrap ticks).
- [ ] `TIM2_IRQn` and `EXTI1_IRQn` have equal NVIC preemption priority (`1U`).
- [ ] All three `new HardwareTimer(...)` pointers are checked for `nullptr` before dereferencing.
- [ ] `Task_DisplayTelemetry` checks `len > 0 && (size_t)len < sizeof(uart_buf)`.
- [ ] Stale comments in `config.h` and `sketch.ino` match `ADR-0002`, `ADR-0003`, and `delayMicroseconds(12)`.
- [ ] `make -C tests test` still passes cleanly; `./scripts/build_stm32.sh` compiles cleanly with zero project warnings if `arduino-cli` is available.
