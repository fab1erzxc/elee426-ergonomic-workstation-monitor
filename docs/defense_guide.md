# ELEE426 Oral Defense Cheat Sheet

**Project:** Ergonomic Workstation Monitor with Proximity Sensing and Adaptive Lighting  
**Target:** `STM32F103C8` (Blue Pill, ARM Cortex-M3 @ 72 MHz) in Wokwi  
**Deadlines:** Topic Proposal Email by **2026-12-10** | Final Presentation & Defense by **2026-12-28**

---

## 1. Live Demo Flow (2–3 Minutes on Screen)

Keep Wokwi open with the **Serial Monitor** visible (`DEMO_MODE = 1`: `25 s` work, `5 s` break, `3 s` posture grace, `8 s` away timeout):

1. **Boot & Heartbeat (`15 s`):** Point out `[BOOT] 01..05`, three `[RUN]` RMS task lines, Green LED (`PB0`), LCD `IDLE 00:25 / D:070cm L:024%`, and `1000 ms` `TICK=...` telemetry (the very first boot line shows `DIST=0,PWM=5` before the first echo completes and slew ramps up, settling quickly to `DIST=70,PWM=24`).
2. **Adaptive Lighting (`20 s`):** Slide `ldr1` dark (`LUX_ADC >= 3950`) -> point out white LED ramping in `5%` slew steps to `100%`; slide bright -> ramps smoothly to `0%`.
3. **Posture Warning (`25 s`):** Slide `us1` `< 45 cm` -> wait `3 s` (`T_POSTURE_GRACE`) -> Red LED (`PB1`), double-beep (`PB8`), `[EVT] FSM: IDLE -> POSTURE_WARNING (POSTURE_GRACE_EXPIRED)`, LCD `POSTURE!`; return to `70 cm` (or `115 cm` hysteresis) -> auto-restores `IDLE`.
4. **Pomodoro + Continuity + Reset (`45 s`):**
   - Short press `btn1` (`PB12`) -> `WORK_FOCUS` starts counting down (`25 -> 24`).
   - Briefly slouch `< 45 cm` for `3 s` -> show `TMR` **keeps counting** during `POSTURE_WARNING`, then recover back to `WORK_FOCUS` (or let it finish into `5 s` `BREAK_TIME` with `1 Hz` blinking green LED).
   - Start `WORK_FOCUS` again and **hold** `btn1` `>= 1.5 s` -> immediate `400 ms` chime + reset to `IDLE 00:25`.
   - Type `NORMAL` in Serial Monitor -> `[EVT] MODE=NORMAL,TMR=1500` (`25:00` on LCD), then `DEMO` -> `[EVT] MODE=DEMO,TMR=25` (`00:25` on LCD).
5. **Away Sleep & Wakeup (`25 s`):** Slide `us1` `> 120 cm` for `8 s` -> `[EVT] ENTER_LOW_POWER`, `PWM=0%`, LEDs off, LCD backlight off (`SLEEP MODE`), `TMR` frozen; wake via `us1 <= 110 cm` (`WAKEUP: PROXIMITY`; `111–120 cm` stays asleep) or `btn1` (`WAKEUP: BUTTON`).

---

## 2. Quick Numbers to Remember

- **CPU & Footprint:** ARM Cortex-M3 (`STM32F103C8`), `38,008 B` Flash (`57%`), `1,952 B` RAM (`9%`), `54/54` host unit tests passing (`-std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic`).
- **RMS Utilization:** $U = \frac{5}{100} + \frac{2}{200} + \frac{15}{500} = 0.05 + 0.01 + 0.03 = 9\%$ vs Liu–Layland bound $3(2^{1/3}-1) \approx 77.98\%$.
- **Distance Zones:** `< 45 cm` (`TOO_CLOSE`), `45–110 cm` (`NORMAL`), `111–120 cm` (`HYSTERESIS`), `> 120 cm` or `>= 2/3` timeouts (`AWAY`).
- **Pin Map Highlights:** `PA0` LDR (`ADC1_IN0`), `PA1`/`PA4` HC-SR04 (`EXTI1`+`TIM2`), `PA6` Lamp (`TIM3_CH1`), `PA9`/`PA10` UART, `PB0`/`PB1` LEDs, `PB6`/`PB7` I2C1 (`0x27`), `PB8` Buzzer (`TIM4_CH3`), `PB12` Button (`EXTI12`).

---

## 3. Likely Instructor Questions & Crisp 2–3 Sentence Answers

### Q1. How do you handle the pushbutton (`EXTI`) without bouncing or blocking the CPU?
`PB12` uses `INPUT_PULLUP` and an `EXTI12` `CHANGE` interrupt (`isr_button_exti`) that only records the pin state and `millis()` timestamp in under `0.1 ms`. `Task_ControlFSM` polls `button_poll()` every `200 ms` inside a brief `noInterrupts()`/`interrupts()` critical section, enforcing a `50 ms` software debounce window and distinguishing short presses (`< 1.5 s`) from immediate `1.5 s` long-hold resets.

### Q2. How do you measure ultrasonic distance without blocking `pulseIn()`?
`Task_SensorAcquire` fires a `12 µs` trigger pulse on `PA4`—the only microsecond wait in the firmware—and harvests the echo pulse width asynchronously on the next `100 ms` tick. `TIM2` runs continuously at `1 MHz` (`1 µs/tick`, `ARR = 0xFFFF`), and `isr_echo_exti` (`EXTI1` on `PA1`) captures `TIM2->CNT` on rising and falling edges with overflow wraparound protection, followed by a 3-sample median filter to reject single outliers or isolated timeouts.

### Q3. Why did you use `EXTI1` + `TIM2->CNT` instead of `TIM2_CH2` Input Capture (`ADR-0002`)?
We initially implemented `TIM2_CH2` hardware Input Capture on `PA1` and ran an instrumented probe in Wokwi (`TIM2->CCER=0x10`, `DIER=0x5`). The probe proved `TIM2->CNT` counts cleanly at `1 MHz` and `PA1` receives the exact `23,532 µs` pulse, but Wokwi's `board-stm32-bluepill` emulator never latches `TIM2->SR` capture flags (`cap_irq=0`), so `EXTI1` + `TIM2->CNT` preserves microsecond timer precision non-blockingly.

### Q4. How does adaptive lighting avoid flickering from ADC noise?
`ADC1_IN0` (`PA0`) is sampled at `12-bit` resolution (`0..4095`) every `100 ms` and smoothed with a 5-point ring-buffer moving average (`sensors_lux_filter_push`). The inverse brightness map drives `TIM3_CH1` hardware PWM (`PA6`, `1 kHz`) through a `±2%` hysteresis deadband (still allowing `0%` and `100%` endpoints) and a `±5%` slew-rate limiter per `200 ms` tick, keeping transitions smooth.

### Q5. Why did you choose I2C for the LCD and UART for telemetry instead of SPI?
`I2C1` (`PB6`/`PB7`) drives the `16x2` LCD (`0x27`) over just two open-drain wires, saving GPIO pins compared to SPI's 4+ lines (`MOSI`/`MISO`/`SCK`/`CS`) while easily meeting the `500 ms` text refresh rate. `USART1` (`PA9`/`PA10`) provides direct point-to-point ASCII telemetry (`115200 8N1`) and runtime command input to the Serial Monitor without extra hardware. *(Note per `ADR-0003`: because Wokwi `$serialMonitor:TX` outputs `9600` baud and `USART1->SR` keeps `RXNE=0`, `EXTI10` + `micros()` decodes incoming commands non-blockingly.)*

### Q6. Why did you replace FreeRTOS with `scheduler.c`, and is your RMS analysis still valid (`ADR-0001`)?
An instrumented Wokwi test (preserved in git at commit `3316dbb`) proved `STM32FreeRTOS` (`ARM_CM3`) fails Wokwi's NVIC priority-bit probe (`port.c:302/311`) and `SVC` first-task dispatch (`port.c:202` `prvTaskExitError`), and Wokwi omits `BASEPRI`. Per the PRD fallback, `scheduler.c` executes the exact same Rate Monotonic task set (`100/200/500 ms`) registered shortest-period-first via `SysTick`/`millis()` with `uint32_t` wraparound safety. Total utilization is `9%`, far under the `77.98%` Liu–Layland bound — but that bound is a result for preemptive fixed-priority scheduling, so I use it as a utilisation margin, not a guarantee; the real argument is the per-slot worst-case response time (`<= 22 ms`), which is well inside every deadline.

### Q7. How is your FSM structured and how does `POSTURE_WARNING` preserve the Pomodoro session?
`fsm.c` implements five explicit states (`IDLE`, `WORK_FOCUS`, `POSTURE_WARNING`, `BREAK_TIME`, `LOW_POWER_SLEEP`) driven by pure functions (`fsm_step`, `fsm_handle_button`) that return `FsmEvent_t` (`from_state`, `to_state`, `cause`) and delegate work/break phase counters to `pomodoro.c` — verified within our `54`-test host C suite across all pure-C modules (`fsm`, `pomodoro`, `echo_capture`, `sensors`, `actuators`, `telemetry`, `scheduler`). When `< 45 cm` persists past `T_POSTURE_GRACE`, `fsm_step` saves `prev_state` (`IDLE` or `WORK_FOCUS`) before entering `POSTURE_WARNING`, keeps advancing the `1 s` Pomodoro countdown if `prev_state == WORK_FOCUS`, and restores `prev_state` automatically once distance returns to `45–120 cm`.

### Q8. How does Low-Power Sleep work, and what hardware blocks are missing in Wokwi?
After `T_AWAY_TIMEOUT` (`8 s` demo / `30 s` normal) beyond `120 cm`, `STATE_LOW_POWER_SLEEP` ramps lamp PWM smoothly to `0%` (`±5%/200 ms` slew, `<= 4 s`) and holds `0%`, turns off LEDs, buzzer, and LCD backlight (`SLEEP MODE`), pauses `TMR`, throttles sensor polling from `100 ms` to `1000 ms`, and executes ARM `__WFI()` in `loop()` until `SysTick` or `EXTI12`. On physical STM32F103 silicon we would additionally enter `PWR` Stop mode (`SLEEPDEEP`), stream `ADC1` via `DMA1`, and enable `IWDG` (`40 kHz` LSI watchdog), which are not emulated by Wokwi's Blue Pill model.

### Q9. What if `I2C1` hangs in your cooperative scheduler without an `IWDG` watchdog?
Because `scheduler.c` is cooperative, an unrecovered `I2C1` lockup (e.g., stuck `SDA`) inside `Task_DisplayTelemetry` would stall all tasks, and Wokwi does not emulate `IWDG`. In firmware we minimize bus exposure with a row-diff cache (`hal_lcd_write_row`), and on physical silicon we would enable the `40 kHz` LSI `IWDG` alongside a bounded `Wire` timeout and 9-clock `SCL` bus-recovery routine.

### Q10. Are `5 / 2 / 15 ms` measured WCETs, and why does the preemptive $R_3$ formula apply to cooperative scheduling?
`5 / 2 / 15 ms` are conservative target WCET budgets (dominated by I2C LCD writes in `Task_DisplayTelemetry`), not DWT cycle-counter measurements, leaving a `68.98%` margin below the `77.98%` Liu–Layland bound. The fixed-point formula $R_3 = 15 + \lceil R_3/100 \rceil \cdot 5 + \lceil R_3/200 \rceil \cdot 2 = 22\text{ ms}$ agrees with cooperative non-preemptive execution ($C_1 + C_2 + C_3 = 22\text{ ms}$) only because $22 \le T_1 = 100\text{ ms}$, so no second `100 ms` release occurs within the burst.

### Q11. What happens to the Pomodoro timer if the user walks away into `LOW_POWER_SLEEP` during `BREAK_TIME`?
Keeping leftover break seconds in a single shared timer caused a subtle bug: waking into `IDLE` and pressing start could launch a `3 s` work interval instead of a full session. `pomodoro.c` solves this structurally with independent `work_remaining_sec` and `break_remaining_sec` counters: waking from a sleep entered during `BREAK_TIME` calls `pomodoro_cancel_break()`, resetting to a full work session (`25 s` demo / `25 min` normal), while sleeping from `WORK_FOCUS`, `IDLE`, or `POSTURE_WARNING` preserves the paused work timer.

### Q12. What real-silicon Blue Pill gotchas would you change before flashing physical hardware?
Three concrete changes: (1) add a `1 kΩ / 2 kΩ` resistive voltage divider on `PA1` (`~3.33 V`) because `PA1` is not 5V-tolerant for the HC-SR04 `ECHO` output; (2) run `PA10` on hardware `USART1_RX` at `115200` baud to match `PA9` TX instead of Wokwi's `9600`-baud workaround; and (3) replace bare `__WFI()` (which wakes `1000×/s` on `SysTick`) with `PWR` Stop mode (`SLEEPDEEP`) gated on `EXTI` / `RTC` for microamp sleep.

### Q13. How does `EXTI10` software UART RX behave under real-hardware noise, and why can CLI latency reach `500 ms`?
`EXTI10` software RX (`ADR-0003`) is a Wokwi-only workaround hardened against short mid-frame glitches (`nbits == 0` drop) and extreme interval wraps; on physical hardware it would be gated behind `#ifdef WOKWI_SIM` in favor of hardware `USART1_RX` with `16×` oversampling. Command latency can reach `<= 500 ms` because `Task_DisplayTelemetry` invokes `sw_uart_rx_flush()` and drains the parser on its `500 ms` RMS period, which is responsive for human CLI input without elevating telemetry priority.

---

## 4. Краткая шпаргалка на русском (RU Study Notes)

- **Порядок живого показа (`DEMO_MODE = 1`):**
  1. Старт -> `[BOOT] 01..05`, три `[RUN]`, Green LED (`PB0`), LCD `IDLE 00:25`, строка `TICK=...` каждую `1000 ms` (самая первая строка при старте показывает `DIST=0,PWM=5` до первого эха и разгона ШИМ, затем быстро стабилизируется на `DIST=70,PWM=24`).
  2. Свет (`ldr1`): в темноту -> плавный разгон ШИМ (`+5%` за `200 ms`) до `100%`; на яркий свет -> спад до `0%`.
  3. Осанка (`us1 < 45 cm` на `3 s`): Red LED (`PB1`), двойной сигнал зуммера каждые `5 s`, возврат на `70 cm` / `115 cm` восстанавливает исходное состояние (`prev_state`).
  4. Таймер (`btn1`, `PB12`): короткое нажатие — старт/пауза (`IDLE <-> WORK_FOCUS`), при `POSTURE_WARNING` отсчёт не сбрасывается; удержание `>= 1.5 s` — мгновенный сброс со звуком; команды `NORMAL` / `DEMO` в Serial Monitor переключают длительность на лету.
  5. Уход (`us1 > 120 cm` на `8 s`): `LOW_POWER_SLEEP` (`PWM=0%`, подсветка LCD выкл., `SLEEP MODE`, опрос `1000 ms`, `__WFI()`). Возврат `<= 110 cm` (`111–120 cm` остаётся во сне) или кнопка `btn1` будят систему в `IDLE` с сохранением рабочего `TMR` (а если ушли в сон во время `BREAK_TIME`, `pomodoro_cancel_break()` сбрасывает таймер на полную рабочую сессию `25 s` / `25 min`).
- **Три аппаратных обхода Wokwi (ADRs), о которых важно уверенно сказать на защите:**
  1. `ADR-0001`: `STM32FreeRTOS` падает в `port.c:302/311` и `SVC` (`prvTaskExitError`), поэтому применен fallback из PRD — детерминированный RMS-планировщик на `SysTick`/`millis()` (`scheduler.c`) с теми же периодами `100/200/500 ms` ($U = 9\% \le 77.98\%$).
  2. `ADR-0002`: `TIM2_CH2` Input Capture в Wokwi не защёлкивает флаг `CC2IF`, поэтому эхо-импульс читается через `EXTI1` (`PA1`) + аппаратный счётчик `TIM2->CNT` (`1 MHz`).
  3. `ADR-0003`: Wokwi Serial Monitor шлёт команды на `PA10` на `9600` бод при `RXNE=0`, поэтому `SwUartRx_t` декодирует их по `EXTI10` + `micros()`, не мешая `115200` TX на `PA9`.
- **Пять каверзных вопросов преподавателя (быстрые тезисы):**
  1. **Зависание `I2C1` без `IWDG`:** при кооперативном планировщике зависший `I2C1` остановит задачи (Wokwi не эмулирует `IWDG`); сейчас трафик снижен кэшем строк LCD (`hal_lcd_write_row`), а на реальной плате включаются `IWDG` (`40 kHz` LSI), таймаут `Wire` и 9-тактовый сброс `SCL`.
  2. **Бюджет WCET (`5/2/15 ms`) и формула $R_3$:** это консервативные целевые бюджеты (не замер DWT), а вытесняющая формула $R_3 = 22\text{ ms}$ совпадает с кооперативной суммой $C_1 + C_2 + C_3 = 22\text{ ms}$ только потому, что $22 \le T_1 = 100\text{ ms}$.
  3. **Уход в сон во время `BREAK_TIME`:** в `pomodoro.c` счётчики работы и перерыва разделены; при пробуждении `pomodoro_cancel_break()` сбрасывает прерванный перерыв на полную рабочую сессию (`25 s` / `25 min`), чтобы старт работы не запускался с остатком перерыва.
  4. **Реальный Blue Pill vs Wokwi:** для `5V ECHO` нужен делитель `1 kΩ / 2 kΩ` перед не-5V-толерантным `PA1`; на `PA10` включается аппаратный `USART1_RX` на `115200`; вместо одного `__WFI()` (просыпается `1000×/s` от `SysTick`) используется `PWR` Stop mode (`SLEEPDEEP`).
  5. **Шум на `EXTI10` и задержка `<= 500 ms`:** программный RX защищён от коротких глитчей (`nbits == 0`) и переполнений, но на реальной плате закрывается под `#ifdef WOKWI_SIM` в пользу аппаратного `USART1_RX`; задержка команд до `500 ms` вызвана периодом `Task_DisplayTelemetry` (`sw_uart_rx_flush`), что незаметно для ручного CLI.
