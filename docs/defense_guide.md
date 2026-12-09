# ELEE426 Oral Defense Cheat Sheet

**Project:** Ergonomic Workstation Monitor with Proximity Sensing and Adaptive Lighting  
**Target:** `STM32F103C8` (Blue Pill, ARM Cortex-M3 @ 72 MHz) in Wokwi  
**Deadlines:** Topic Proposal Email by **2026-12-10** | Final Presentation & Defense by **2026-12-28**

---

## 1. Live Demo Flow (2–3 Minutes on Screen)

Keep Wokwi open with the **Serial Monitor** visible (`DEMO_MODE = 1`: `25 s` work, `5 s` break, `3 s` posture grace, `8 s` away timeout):

1. **Boot & Heartbeat (`15 s`):** Point out `[BOOT] 01..05`, three `[RUN]` RMS task lines, Green LED (`PB0`), LCD `IDLE 00:25 / D:070cm L:024%`, and `1000 ms` `TICK=...` telemetry.
2. **Adaptive Lighting (`20 s`):** Slide `ldr1` dark (`LUX_ADC >= 3950`) -> point out white LED ramping in `5%` slew steps to `100%`; slide bright -> ramps smoothly to `0%`.
3. **Posture Warning (`25 s`):** Slide `us1` `< 45 cm` -> wait `3 s` (`T_POSTURE_GRACE`) -> Red LED (`PB1`), double-beep (`PB8`), `[EVT] FSM: IDLE -> POSTURE_WARNING (POSTURE_GRACE_EXPIRED)`, LCD `POSTURE!`; return to `70 cm` (or `115 cm` hysteresis) -> auto-restores `IDLE`.
4. **Pomodoro + Continuity + Reset (`45 s`):**
   - Short press `btn1` (`PB12`) -> `WORK_FOCUS` starts counting down (`25 -> 24`).
   - Briefly slouch `< 45 cm` for `3 s` -> show `TMR` **keeps counting** during `POSTURE_WARNING`, then recover back to `WORK_FOCUS` (or let it finish into `5 s` `BREAK_TIME` with `1 Hz` blinking green LED).
   - Start `WORK_FOCUS` again and **hold** `btn1` `>= 1.5 s` -> immediate `400 ms` chime + reset to `IDLE 00:25`.
   - Type `NORMAL` in Serial Monitor -> `[EVT] MODE=NORMAL,TMR=1500` (`25:00` on LCD), then `DEMO` -> `[EVT] MODE=DEMO,TMR=25` (`00:25` on LCD).
5. **Away Sleep & Wakeup (`25 s`):** Slide `us1` `> 120 cm` for `8 s` -> `[EVT] ENTER_LOW_POWER`, `PWM=0%`, LEDs off, LCD backlight off (`SLEEP MODE`), `TMR` frozen; wake via `us1 < 110 cm` (`WAKEUP: PROXIMITY`) or `btn1` (`WAKEUP: BUTTON`).

---

## 2. Quick Numbers to Remember

- **CPU & Footprint:** ARM Cortex-M3 (`STM32F103C8`), `37,836 B` Flash (`57%`), `1,952 B` RAM (`9%`), `52/52` host unit tests passing (`-std=c11 -Wall -Wextra -Werror -pedantic`).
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
`fsm.c` implements five explicit states (`IDLE`, `WORK_FOCUS`, `POSTURE_WARNING`, `BREAK_TIME`, `LOW_POWER_SLEEP`) driven by pure functions (`fsm_step`, `fsm_handle_button`) that return `FsmEvent_t` (`from_state`, `to_state`, `cause`) and delegate work/break phase counters to `pomodoro.c` — verified within our `52`-test host C suite across all pure-C modules (`fsm`, `pomodoro`, `echo_capture`, `sensors`, `actuators`, `telemetry`, `scheduler`). When `< 45 cm` persists past `T_POSTURE_GRACE`, `fsm_step` saves `prev_state` (`IDLE` or `WORK_FOCUS`) before entering `POSTURE_WARNING`, keeps advancing the `1 s` Pomodoro countdown if `prev_state == WORK_FOCUS`, and restores `prev_state` automatically once distance returns to `45–120 cm`.

### Q8. How does Low-Power Sleep work, and what hardware blocks are missing in Wokwi?
After `T_AWAY_TIMEOUT` (`8 s` demo / `30 s` normal) beyond `120 cm`, `STATE_LOW_POWER_SLEEP` ramps lamp PWM smoothly to `0%` (`±5%/200 ms` slew, `<= 4 s`) and holds `0%`, turns off LEDs, buzzer, and LCD backlight (`SLEEP MODE`), pauses `TMR`, throttles sensor polling from `100 ms` to `1000 ms`, and executes ARM `__WFI()` in `loop()` until `SysTick` or `EXTI12`. On physical STM32F103 silicon we would additionally enter `PWR` Stop mode (`SLEEPDEEP`), stream `ADC1` via `DMA1`, and enable `IWDG` (`40 kHz` LSI watchdog), which are not emulated by Wokwi's Blue Pill model.

---

## 4. Краткая шпаргалка на русском (RU Study Notes)

- **Порядок живого показа (`DEMO_MODE = 1`):**
  1. Старт -> `[BOOT] 01..05`, три `[RUN]`, Green LED (`PB0`), LCD `IDLE 00:25`, строка `TICK=...` каждую `1000 ms`.
  2. Свет (`ldr1`): в темноту -> плавный разгон ШИМ (`+5%` за `200 ms`) до `100%`; на яркий свет -> спад до `0%`.
  3. Осанка (`us1 < 45 cm` на `3 s`): Red LED (`PB1`), двойной сигнал зуммера каждые `5 s`, возврат на `70 cm` / `115 cm` восстанавливает исходное состояние (`prev_state`).
  4. Таймер (`btn1`, `PB12`): короткое нажатие — старт/пауза (`IDLE <-> WORK_FOCUS`), при `POSTURE_WARNING` отсчёт не сбрасывается; удержание `>= 1.5 s` — мгновенный сброс со звуком; команды `NORMAL` / `DEMO` в Serial Monitor переключают длительность на лету.
  5. Уход (`us1 > 120 cm` на `8 s`): `LOW_POWER_SLEEP` (`PWM=0%`, подсветка LCD выкл., `SLEEP MODE`, опрос `1000 ms`, `__WFI()`). Возврат `< 110 cm` или кнопка `btn1` будят систему в `IDLE` с сохранением `TMR`.
- **Три аппаратных обхода Wokwi (ADRs), о которых важно уверенно сказать на защите:**
  1. `ADR-0001`: `STM32FreeRTOS` падает в `port.c:302/311` и `SVC` (`prvTaskExitError`), поэтому применен fallback из PRD — детерминированный RMS-планировщик на `SysTick`/`millis()` (`scheduler.c`) с теми же периодами `100/200/500 ms` ($U = 9\% \le 77.98\%$).
  2. `ADR-0002`: `TIM2_CH2` Input Capture в Wokwi не защёлкивает флаг `CC2IF`, поэтому эхо-импульс читается через `EXTI1` (`PA1`) + аппаратный счётчик `TIM2->CNT` (`1 MHz`).
  3. `ADR-0003`: Wokwi Serial Monitor шлёт команды на `PA10` на `9600` бод при `RXNE=0`, поэтому `SwUartRx_t` декодирует их по `EXTI10` + `micros()`, не мешая `115200` TX на `PA9`.
