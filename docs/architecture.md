# Architecture & Technical Specification — Ergonomic Workstation Monitor

**Course:** ELEE426 — Embedded Systems (Fall 2026–2027), Final International University  
**Instructor:** Asst. Prof. Dr. Hamagham Peter Ishaku  
**Target MCU:** STMicroelectronics `STM32F103C8T6` (Blue Pill, ARM Cortex-M3 @ 72 MHz, 64 KB Flash, 20 KB SRAM)  
**Simulation Environment:** Wokwi (`board-stm32-bluepill`)  
**Language:** Modular Embedded C (`-std=c11 -Wall -Wextra -Werror -pedantic`) with a minimal Arduino/STM32duino `.ino` hardware-glue entry point

---

## 1. System Overview & Block Diagram

The Ergonomic Workstation Monitor continuously tracks user posture distance (`HC-SR04`), adapts desk lamp illumination inversely to ambient room light (`LDR` + `PWM`), manages work/rest intervals (`Pomodoro` timer with `EXTI` pushbutton control), enforces software low-power sleep when the user steps away, and presents live status over a `16x2` I2C LCD and `115200` baud UART telemetry.

```mermaid
flowchart LR
    subgraph Inputs ["Sensors & User Input"]
        US["HC-SR04 Ultrasonic<br/>(us1: TRIG PA4, ECHO PA1)"]
        LDR["Photoresistor Module<br/>(ldr1: AO PA0 / ADC1_IN0)"]
        BTN["Pushbutton + Pull-Up<br/>(btn1: PB12 / EXTI12)"]
        UARTRX["Serial Monitor TX<br/>(PA10 / EXTI10 9600 SW RX)"]
    end

    subgraph MCU ["STM32F103C8 (ARM Cortex-M3)"]
        SCHED["SysTick / millis() RMS Scheduler<br/>(scheduler.c: 100 / 200 / 500 ms)"]
        ECHO["echo_capture.c<br/>EXTI1 + TIM2 Echo Capture"]
        SENS["sensors.c<br/>Median-3 Distance & 5-pt LDR Avg"]
        FSM["fsm.c<br/>5-State FSM, Debounce, Zones"]
        POMO["pomodoro.c<br/>Work/Break Phases & Reload"]
        ACT["actuators.c<br/>Inverse Map, ±2% Deadband, ±5% Slew"]
        TEL["telemetry.c<br/>LCD/UART Formatters & CMD Parser"]
        SCHED --> ECHO --> SENS --> FSM --> ACT
        FSM --> POMO --> TEL
        FSM --> TEL
    end

    subgraph Outputs ["Actuators & Telemetry"]
        LAMP["White Desk Lamp LED<br/>(led_lamp: PA6 / TIM3_CH1 PWM 1 kHz)"]
        LEDS["Status LEDs<br/>(PB0 Green, PB1 Red)"]
        BUZ["Piezo Buzzer<br/>(bz1: PB8 / TIM4_CH3 PWM 2 kHz)"]
        LCD["16x2 I2C LCD @ 0x27<br/>(lcd1: PB6 SCL, PB7 SDA)"]
        UARTTX["Serial Monitor RX<br/>(PA9 / USART1_TX 115200 8N1)"]
    end

    US --> ECHO
    LDR --> SENS
    BTN --> FSM
    UARTRX --> TEL
    ACT --> LAMP
    ACT --> LEDS
    ACT --> BUZ
    TEL --> LCD
    TEL --> UARTTX
```

---

## 2. Conflict-Free Pinout & Cortex-M3 Memory-Mapped Peripherals

### 2.1 Verified Pin Allocation (`config.h` & `diagram.json`)

The draft PRD listed `PA8`/`PA9` for HC-SR04 and `PB10` for the buzzer, which conflicted with `USART1` (`PA9`/`PA10`) and `TIM2` channel remapping. All pins were reassigned cleanly on the STM32F103C8 package:

| Wokwi Part ID | Component | Signal / Role | STM32 Pin | Peripheral / Mode |
| --- | --- | --- | --- | --- |
| `ldr1` | `wokwi-photoresistor-sensor` | `AO` Ambient Light | `PA0` | `ADC1_IN0` (12-bit, `0..4095`) |
| `us1` | `wokwi-hc-sr04` | `ECHO` Pulse Width | `PA1` | `EXTI1` (`CHANGE`) + `TIM2->CNT` (1 MHz) |
| `us1` | `wokwi-hc-sr04` | `TRIG` 12 µs Pulse | `PA4` | `GPIOA` Push-Pull Output |
| `led_lamp` | `wokwi-led` (White, 220 Ω) | Lamp Brightness | `PA6` | `TIM3_CH1` Hardware PWM (`1 kHz`, `0–100%`) |
| `$serialMonitor` | Serial Monitor | `RX` (MCU `TX`) | `PA9` | `USART1_TX` (`115200 8N1`) |
| `$serialMonitor` | Serial Monitor | `TX` (MCU `RX`) | `PA10` | `USART1_RX` / `EXTI10` SW UART RX (`9600`) |
| `led_green` | `wokwi-led` (Green, 220 Ω) | OK / Break Blink | `PB0` | `GPIOB` Push-Pull Output |
| `led_red` | `wokwi-led` (Red, 220 Ω) | Posture Alert | `PB1` | `GPIOB` Push-Pull Output |
| `lcd1` | `wokwi-lcd1602` (`0x27`) | `SCL` Clock | `PB6` | `I2C1_SCL` (Open-Drain + Pull-Up) |
| `lcd1` | `wokwi-lcd1602` (`0x27`) | `SDA` Data | `PB7` | `I2C1_SDA` (Open-Drain + Pull-Up) |
| `bz1` | `wokwi-buzzer` | Alert / Chime | `PB8` | `TIM4_CH3` Hardware PWM (`2 kHz`, `0%`/`50%`) |
| `btn1` | `wokwi-pushbutton` | Pomodoro Control | `PB12` | `GPIOB` `INPUT_PULLUP` + `EXTI12` (`CHANGE`) |

> **Real-Silicon Hardware Note:** On a physical STM32F103C8 Blue Pill, `PA1` is not 5V-tolerant; interfacing a 5V HC-SR04 `ECHO` pin requires a `1 kΩ / 2 kΩ` resistive voltage divider (clamping `5 V` to `~3.33 V`) before `PA1`. Wokwi's digital model does not enforce 5V-tolerance limits.

### 2.2 Cortex-M3 Memory Map & Register-Level Access

On the ARM Cortex-M3 (`STM32F103C8`), Flash occupies `0x0800_0000–0x0800_FFFF`, SRAM occupies `0x2000_0000–0x2000_4FFF`, peripherals are memory-mapped from `0x4000_0000` (APB1/APB2), and core system peripherals (`SysTick`, `NVIC`, `SCB`) reside on the Private Peripheral Bus (`0xE000_0000`):

| Peripheral | Bus | Base Address (RM0008) | Usage in Firmware |
| --- | --- | --- | --- |
| `TIM2` | APB1 | `0x4000_0000` | Prescaled to `1 MHz` (`1 µs/tick`, `ARR = 0xFFFF`); `TIM2->CNT` read directly inside `isr_echo_exti` |
| `TIM3` | APB1 | `0x4000_0400` | `CH1` (`PA6`) `1 kHz` hardware PWM driving desk lamp duty cycle |
| `TIM4` | APB1 | `0x4000_0800` | `CH3` (`PB8`) `2 kHz` hardware PWM driving piezo buzzer (`50%` active / `0%` off) |
| `I2C1` | APB1 | `0x4000_5400` | Drives PCF8574 I2C backpack on `16x2` LCD (`0x27`) via `PB6`/`PB7` |
| `AFIO` / `EXTI` | APB2 | `0x4001_0000` / `0x4001_0400` | External interrupts `EXTI1` (`PA1` echo), `EXTI10` (`PA10` SW UART RX), `EXTI12` (`PB12` button) |
| `GPIOA` / `GPIOB` | APB2 | `0x4001_0800` / `0x4001_0C00` | Digital I/O (`CRL`/`CRH`, `IDR`/`ODR`/`BSRR`) for trigger, LEDs, button, alt-functions |
| `ADC1` | APB2 | `0x4001_2400` | 12-bit SAR ADC on `IN0` (`PA0`) reading LDR voltage divider |
| `USART1` | APB2 | `0x4001_3800` | Hardware `115200 8N1` serial TX on `PA9` (`SR`, `DR`, `BRR`, `CR1`) |
| `SysTick` / `NVIC` | PPB | `0xE000_E010` / `0xE000_E100` | `1 ms` monotonic `millis()` tick driving the RMS scheduler; `WFI` wake-up source |

**Compiled Footprint (`build/sketch.ino.elf`):** `38,008 B` Flash (`57%` of `65,536 B`) and `1,952 B` static RAM (`9%` of `20,480 B`).

---

## 3. Firmware Architecture & Signal Conditioning

The codebase isolates the pure-C control logic from Arduino/STM32 HAL calls, so the modules below are exercised on the host under `gcc -std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic`. The remaining application rules that live in the HAL glue (`sketch.ino`: sleep polling throttle, heartbeat gating, LCD diff cache) are covered by the Wokwi end-to-end runbook instead:

| File | Responsibility | Key Interfaces |
| --- | --- | --- |
| `config.h` | Pin map, RMS periods, thresholds, `DEMO_MODE` macro | `TASK_PERIOD_*`, `DIST_*`, `POSTURE_*`, `AWAY_*`, `LUX_*` |
| `types.h` | Domain enums, transition event & state structures | `SystemState_t`, `DistanceZone_t`, `FsmCause_t`, `FsmEvent_t`, `SensorData_t`, `SystemContext_t` |
| `scheduler.c/.h` | RMS-sorted cooperative slot dispatcher (`millis()`) | `scheduler_init`, `scheduler_add`, `scheduler_update` |
| `sensors.c/.h` | Ultrasonic conversion, median-3 filter, sleep-poll reset, 5-pt LDR avg | `sensors_pulse_us_to_cm`, `sensors_update`, `sensors_update_sleep`, `sensors_lux_filter_push` |
| `echo_capture.c/.h` | Non-blocking `EXTI1` + `TIM2->CNT` echo capture state machine & 65 ms wrap guard | `echo_capture_init`, `echo_capture_arm`, `echo_capture_edge`, `echo_capture_overflow`, `echo_capture_take` |
| `actuators.c/.h` | Inverse LDR->PWM map, `±2%` deadband, `±5%` slew, double-beep | `actuators_lux_adc_to_pwm_pct`, `actuators_apply_pwm_deadband`, `actuators_slew_limit_pwm` |
| `fsm.c/.h` | EXTI debounce, zone classifier, posture/sleep/work-break FSM returning `FsmEvent_t` | `button_isr_edge`, `button_poll`, `fsm_step`, `fsm_handle_button`, `fsm_set_demo_mode` |
| `pomodoro.c/.h` | Independent work/break phase counters, drift-free 1 s tick, profile reload rule | `pomodoro_init`, `pomodoro_start_work`, `pomodoro_start_break`, `pomodoro_pause`, `pomodoro_cancel_break`, `pomodoro_reset`, `pomodoro_tick`, `pomodoro_set_demo_mode`, `pomodoro_remaining_sec` |
| `telemetry.c/.h` | `16x2` LCD & UART formatters (incl. `[EVT] FSM: ...`), CLI parser, `9600` SW UART RX | `telemetry_format_lcd`, `telemetry_format_uart_status`, `telemetry_format_fsm_event`, `telemetry_format_mode_event`, `sw_uart_rx_*`, `telemetry_uart_cmd_*` |
| `sketch.ino` | Hardware init, ISRs (`EXTI1/10/12`, `TIM2` OVF), RMS task wiring | `setup()`, `loop()`, `Task_SensorAcquire`, `Task_ControlFSM`, `Task_DisplayTelemetry` |

### 3.1 Sensor Filtering & Control Algorithms

1. **Ultrasonic Distance (`echo_capture.c`, `sensors.c`):**
   - `Task_SensorAcquire` consumes the previous non-blocking `EXTI1`+`TIM2->CNT` pulse width via `echo_capture_take()` (`58..25000 µs` valid bounds, $\text{cm} = \lfloor t_{\mu\text{s}} / 58 \rfloor$) before re-arming `echo_capture_arm()` and firing the next `12 µs` `TRIG` pulse on `PA4`. Single counter wraps (`<= 65535 µs`) are measured cleanly; pulses longer than one 16-bit wrap or stuck-high echoes hitting two overflows abort cleanly without spoofing the next cycle.
   - Timeouts are encoded as `US_TIMEOUT_SENTINEL` (`0xFFFF`) inside a 3-sample median window (`DistanceFilter_t`). Single high/low glitches and isolated timeouts are rejected; `>= 2` timeouts in 3 samples mark `distance_valid = false` (`ZONE_AWAY`). During `STATE_LOW_POWER_SLEEP`, `Task_SensorAcquire` calls `sensors_update_sleep()`, which resets the median-3 window so the first valid return reading wakes on one sleep poll rather than waiting for two samples.
2. **Distance Zones & Hysteresis (`fsm.c`):**
   - `< 45 cm`: `ZONE_TOO_CLOSE` (starts `T_POSTURE_GRACE`: `3 s` demo / `10 s` normal).
   - `45–110 cm`: `ZONE_NORMAL` (resets posture/away timers, green LED ON; any valid distance `<= 110 cm` wakes `LOW_POWER_SLEEP`).
   - `111–120 cm`: `ZONE_HYSTERESIS` (neutral band — resets posture/away counters while awake, restores `prev_state` from `POSTURE_WARNING`, but stays asleep in `LOW_POWER_SLEEP`).
   - `> 120 cm` or `distance_valid == false`: `ZONE_AWAY` (starts `T_AWAY_TIMEOUT`: `8 s` demo / `30 s` normal).
3. **Adaptive Ambient Lighting (`sensors.c`, `actuators.c`):**
   - `ADC1_IN0` (`0..4095`) is smoothed by an $O(1)$ 5-sample ring-buffer moving average (`LuxFilter_t`).
   - On Wokwi's `wokwi-photoresistor-sensor` divider (LDR to GND, 10 kΩ pull-up to 3.3 V), bright rooms produce low ADC (`<= 60` -> `0%` PWM) and dark rooms produce high ADC (`>= 3950` -> `100%` PWM), delivering inverse brightness relative to ambient lux.
   - A `±2%` hysteresis deadband suppresses ADC jitter (endpoints `0%` and `100%` always pass), and a slew limiter clamps output changes to `±5%` per `200 ms` `Task_ControlFSM` tick (`25%/s` max ramp).
4. **EXTI Button Debounce & Pomodoro FSM (`fsm.c`, `pomodoro.c`, `docs/fsm_diagram.mmd`):**
   - `isr_button_exti` (`EXTI12` `CHANGE`) records edge timestamps in $< 0.1\text{ ms}$; `button_poll` settles `50 ms` debounce under `noInterrupts()`/`interrupts()`, distinguishes short press (`< 1.5 s`, toggles `IDLE <-> WORK_FOCUS` preserving `pomodoro_remaining_sec`) from immediate long hold (`>= 1.5 s`, `400 ms` chime + reset to `IDLE`).
   - `pomodoro.c` owns separate `work_remaining_sec` and `break_remaining_sec` counters plus a drift-free sub-second tick accumulator (`last_tick_ms += elapsed_sec * 1000U`): sleeping during `BREAK_TIME` and waking into `IDLE` cancels the interrupted break (`pomodoro_cancel_break`) so the next `WORK_FOCUS` always starts with a full work session. Switching `DEMO`/`NORMAL` at runtime (`pomodoro_set_demo_mode`) applies an explicit **reload** rule (reloading active/paused counters to the selected profile's full duration) and logs `[EVT] MODE=<DEMO|NORMAL>,TMR=<sec>` via `telemetry_format_mode_event`.
   - `WORK_FOCUS` continues counting down during `POSTURE_WARNING` (`prev_state == WORK_FOCUS`) and transitions to `BREAK_TIME` (`5 s` demo / `5 min` normal, `1 Hz` green LED blink) on zero, then back to `IDLE`.

---

## 4. Serial Communication Interfaces (UART vs SPI vs I2C)

| Property | UART (`USART1`: `PA9`/`PA10`) | SPI (Not Used) | I2C (`I2C1`: `PB6`/`PB7`) |
| --- | --- | --- | --- |
| **Wires** | 2 (`TX`, `RX`, async) | 4+ (`MOSI`, `MISO`, `SCK`, `CS` per slave) | 2 (`SCL`, `SDA` open-drain + pull-ups) |
| **Topology** | Point-to-point full-duplex | Multi-slave star (`CS` pin per device) | Multi-master/multi-slave shared bus |
| **Addressing** | None (point-to-point) | Hardware chip-select (`CS`) lines | 7-bit / 10-bit software address (`0x27`) |
| **Framing & Clock** | Start bit + 8 data + stop (`115200` / `9600` baud), no shared clock | Synchronous clock (`SCK`), continuous bit stream (MHz+) | Synchronous clock (`SCL`, `100 kHz` / `400 kHz`), Start/Addr/ACK/Data/Stop |
| **Project Selection** | **Chosen for Telemetry & CLI:** direct PC/Wokwi Serial Monitor framing with zero extra hardware | Rejected: an SPI LCD would consume 4–5 GPIOs unnecessarily for slow `500 ms` text updates | **Chosen for 16x2 LCD:** only 2 pins (`PB6`/`PB7`), native `0x27` PCF8574 backpack support, leaves GPIOs free |

---

## 5. Real-Time Scheduling & Rate Monotonic Analysis (RMS)

### 5.1 Task Set & Liu–Layland Utilisation Check

| Task / ISR | Trigger / Period ($T_i$) | Deadline ($D_i$) | Target WCET ($C_i$) | RMS Priority | Responsibility |
| --- | --- | --- | --- | --- | --- |
| `ISR_ButtonEXTI` | Aperiodic (`EXTI12`) | `< 1 ms` | `< 0.1 ms` | Hardware IRQ | Capture button edge & `millis()` timestamp |
| `ISR_EchoEXTI` | Aperiodic (`EXTI1`) | `< 1 ms` | `< 0.1 ms` | Hardware IRQ | Latch `TIM2->CNT` on ultrasonic echo edges |
| `ISR_UartRxEXTI` | Aperiodic (`EXTI10`) | `< 1 ms` | `< 0.1 ms` | Hardware IRQ | Sample `9600`-baud `PA10` start/data bit edges |
| `Task_SensorAcquire` | Periodic (`100 ms`) | `100 ms` | `~5 ms` | High (`3`) | Read echo pulse & LDR ADC, run median-3/5-pt filters, pulse `TRIG` |
| `Task_ControlFSM` | Periodic (`200 ms`) | `200 ms` | `~2 ms` | Medium (`2`) | Debounce poll, FSM transitions, timer, lamp slew, LEDs/buzzer |
| `Task_DisplayTelemetry` | Periodic (`500 ms`) | `500 ms` | `~15 ms` | Low (`1`) | Drain UART RX commands, refresh I2C LCD, emit `1000 ms` heartbeat |

**CPU Utilization ($U$):**

$$U = \sum_{i=1}^{3} \frac{C_i}{T_i} = \frac{5}{100} + \frac{2}{200} + \frac{15}{500} = 0.05 + 0.01 + 0.03 = 0.09 \text{ (9.0%)}$$

**Liu–Layland RMS Bound for $n = 3$ periodic tasks:**

$$U_{\text{LL}}(3) = 3\left(2^{1/3} - 1\right) \approx 0.77976 \text{ (77.98%)}$$

$U = 0.09 \le 0.7798$ leaves a $68.98\%$ margin against the Liu–Layland bound. That bound is derived for **preemptive** fixed-priority scheduling, while this firmware dispatches the same task set **cooperatively** in one context, so it is used here as a utilisation sanity check, not as a formal guarantee. The response-time estimates below are what actually bound latency, with $B_i$ as the longest single dispatch pass.

**Worst-Case Response Time (including cooperative non-preemptive blocking $B_i \le C_3 = 15\text{ ms}$):**
- $R_1 \le B_1 + C_1 = 15 + 5 = 20\text{ ms} \ll T_1 = 100\text{ ms}$
- $R_2 \le B_2 + C_2 + C_1 = 15 + 2 + 5 = 22\text{ ms} \ll T_2 = 200\text{ ms}$
- $R_3 = C_3 + \lceil R_3/100 \rceil C_1 + \lceil R_3/200 \rceil C_2 = 15 + 5 + 2 = 22\text{ ms} \ll T_3 = 500\text{ ms}$

### 5.2 Hyperperiod Gantt Timeline (`0–500 ms` RMS Schedule)

```text
Time (ms): 0    22        100  105       200  207       300  305       400  407       500  522
           |====|.........|====|.........|====|.........|====|.........|====|.........|====|
Sensor(P3) [0-5]          [100-105]      [200-205]      [300-305]      [400-405]      [500-505]
Control(P2) [5-7]                         [205-207]                     [405-407]      [505-507]
Display(P1)  [7-22]                                                                     [507-522]
```

| Window (`ms`) | `0–22` | `100–105` | `200–207` | `300–305` | `400–407` | `500–522` |
| --- | --- | --- | --- | --- | --- | --- |
| **`Task_SensorAcquire` (100 ms, Prio 3)** | `0–5` | `100–105` | `200–205` | `300–305` | `400–405` | `500–505` |
| **`Task_ControlFSM` (200 ms, Prio 2)** | `5–7` | — | `205–207` | — | `405–407` | `505–507` |
| **`Task_DisplayTelemetry` (500 ms, Prio 1)** | `7–22` | — | — | — | — | `507–522` |
| **CPU State (`loop()`)** | Active (`22 ms`) | Active (`5 ms`) | Active (`7 ms`) | Active (`5 ms`) | Active (`7 ms`) | Active (`22 ms`) |
| **Idle Slack (`loop()` poll; `__WFI()` in SLEEP)** | `22–100` (`78 ms`) | `105–200` (`95 ms`) | `207–300` (`93 ms`) | `305–400` (`95 ms`) | `407–500` (`93 ms`) | Next hyperperiod |

### 5.3 FreeRTOS Synchronization Design vs Wokwi Cooperative Fallback (`ADR-0001`)

- **Syllabus RTOS Architecture (preserved at git commit `3316dbb`):** Preemptive `STM32FreeRTOS` tasks scheduled via `vTaskDelayUntil`, using a FreeRTOS **mutex** (`xSemaphoreCreateMutex`) guarding shared `SensorData_t`, and an **event queue** (`xQueueSend` of `FsmEvent_t`) decoupling `Task_ControlFSM` from `Task_DisplayTelemetry`. That commit is historical evidence of the RTOS design rather than a current code path: it contains no `EXTI12` handler and no `xSemaphoreGiveFromISR`.
- **Verified Wokwi Emulator Deviation (`docs/adr/0001-systick-scheduler-fallback.md`):** An instrumented run on Wokwi `board-stm32-bluepill` proved `STM32FreeRTOS` (`ARM_CM3`) fails the NVIC priority-bit probe inside `xPortStartScheduler()` (`port.c:302/311`) and never dispatches `SVC 0` in `vPortStartFirstTask()` (falling into `prvTaskExitError`, `port.c:202`), while Wokwi omits `BASEPRI` (`BCA182-RoomMonitor` L-07/L-08).
- **Applied PRD Fallback (`scheduler.c`):** `scheduler_add()` sorts tasks ascending by `period_ms` (RMS order) and `scheduler_update()` dispatches due slots on the `1 ms` `SysTick` (`millis()`) timebase with wraparound-safe `(int32_t)(now_ms - next_run_ms) >= 0` arithmetic and stall resync. Because all three tasks execute sequentially in one context, mutex/queue overhead is eliminated while preserving RMS ordering and `noInterrupts()`/`interrupts()` critical sections for ISR-shared buffers (`g_echoCapture`, `g_btnDebouncer`, `g_swUartRx`).

---

## 6. Hardware/Software Co-Design & SoPC Partitioning

| Subsystem | Partition | Hardware Block | Firmware Responsibility | Rationale |
| --- | --- | --- | --- | --- |
| **Lamp & Buzzer Waveforms** | **Hardware** | `TIM3_CH1` (`1 kHz`), `TIM4_CH3` (`2 kHz`) | Compute `0–100%` duty, `±2%` deadband, `±5%` slew, `5 s` beep cadence | Cycle-accurate PWM waveforms in timer silicon eliminate CPU bit-banging jitter |
| **Ultrasonic Echo Timing** | **HW + SW** | `TIM2` `1 MHz` free-running counter + `EXTI1` | Trigger `12 µs` pulse, subtract `CNT` edges, median-3 outlier rejection | Hardware counter achieves `1 µs` (`~0.17 mm`) resolution without blocking `pulseIn()` |
| **Analog Light Acquisition** | **HW + SW** | `ADC1` 12-bit SAR converter | Trigger conversion at `100 ms`, 5-point moving average, inverse LUT/linear map | Silicon SAR handles analog sampling; SW filter & deadband are easily tuned |
| **LCD & Serial Framing** | **HW + SW** | `I2C1` (`PB6/PB7`), `USART1_TX` (`PA9`) | `16x2` line diff cache (`hal_lcd_write_row`), `sprintf` telemetry, `EXTI10` RX fallback | Hardware `I2C1`/`USART1` serialize bytes; SW batches updates to `500/1000 ms` |
| **Control Policy & Timer** | **Software** | `SysTick` (`1 ms`) | `button_poll` debounce, 5-state FSM, grace/away timers, Pomodoro countdown | Control rules and `DEMO`/`NORMAL` profiles change frequently and fit cleanly in C |

**SoPC / FPGA Equivalency (ELEE426 Chapters 11–12):** In an Intel Quartus Prime / Platform Designer SoPC architecture (e.g., Nios II soft-core + Avalon-MM interconnect), `TIM2`/`TIM3`/`TIM4`, `ADC`, `I2C`, `UART`, and `GPIO/PIO` map directly to memory-mapped Avalon IP peripherals at fixed base addresses, while the `sensors.c` / `fsm.c` / `actuators.c` logic executes as C firmware on the soft processor across the exact same hardware/software boundary.

---

## 7. Low-Power, Reliability & Wokwi Simulator Limitations

### 7.1 Software Low-Power Sleep Strategy vs STM32 Hardware `PWR`

- **Implemented in `STATE_LOW_POWER_SLEEP`:**
  1. Lamp PWM ramps smoothly to `0%` via the `±5%` per `200 ms` slew limiter (`<= 4 s` from `100%`) and stays `0%`; Green/Red LEDs OFF, Buzzer OFF, LCD backlight OFF (`SLEEP MODE MM:SS`), Pomodoro countdown paused (`TMR` preserved).
  2. `Task_SensorAcquire` throttles ultrasonic/ADC polling from `100 ms` to `1000 ms` (`SENSOR_SLEEP_PERIOD_MS`).
  3. `loop()` executes ARM `__WFI()` (Wait For Interrupt), halting the Cortex-M3 clock until the next `SysTick` (`1 ms`) or `EXTI12` button edge.
- **Physical Hardware Contrast (real STM32F103 vs Wokwi):** On physical silicon, true deep sleep uses `PWR->CR` (`PDDS`/`LPDS`) + `SCB->SCR |= SLEEPDEEP` to enter **Stop Mode** (gating `SysTick` and HSI/HSE/PLL clocks down to ~`20 µA`, waking strictly on `EXTI` lines or `RTC` Alarm), **DMA1** to stream `ADC1` without CPU wakeups, and **IWDG** (clocked by the independent `40 kHz` LSI RC oscillator) to reset hung tasks. Because Wokwi's `board-stm32-bluepill` does not simulate `PWR` Stop/Standby, `DMA`, `RTC`, or `IWDG` registers, those blocks are covered architecturally, while the software low-power behaviour — output quiescing, `1000 ms` acquisition throttling and `__WFI()` in `loop()` — is exercised in simulation. Because `SysTick` keeps ticking at `1 kHz`, `__WFI()` wakes roughly every millisecond and saves no measurable energy; it is an architectural placeholder for the hardware Stop-mode design, not a power measurement.

### 7.2 Documented Wokwi `board-stm32-bluepill` Deviations (ADRs)

1. **`ADR-0001` — Cooperative SysTick RMS Scheduler:** Replaces preemptive `STM32FreeRTOS` (`port.c:302/311` NVIC probe + `port.c:202` `SVC` dispatch failure) while preserving the `100/200/500 ms` RMS order (`docs/adr/0001-systick-scheduler-fallback.md`).
2. **`ADR-0002` — `EXTI1` + `TIM2->CNT` Echo Capture:** Live probe proved `TIM2_CH2` Input Capture (`CC2IF`) never latches in Wokwi (`TIM2->SR = 0x0`); `EXTI1` on `PA1` timestamps `TIM2->CNT` (`1 µs/tick`) with overflow guard (`docs/adr/0002-exti-plus-tim2-echo-capture.md`).
3. **`ADR-0003` — `EXTI10` + `micros()` 9600-Baud SW UART RX:** Live probe proved Wokwi `$serialMonitor:TX` transmits at `9600` baud (`104 µs/bit`) while `USART1->SR` keeps `RXNE = 0`; `SwUartRx_t` decodes `DEMO`/`NORMAL`/`TOGGLE` commands non-blockingly on `PA10` alongside `115200` TX on `PA9` (`docs/adr/0003-exti10-sw-uart-rx-9600.md`).

---

## 8. Verification Summary

- **Host C Unit & Behavioral Suite (`make -C tests test`, `-std=c11 -Wall -Wextra -Werror -pedantic`):** **52 / 52 passing** across `test_baseline` (5), `test_scheduler` (7), `test_posture` (13), `test_lighting` (7), `test_pomodoro` (11), and `test_sleep` (9).
- **STM32F103C8 Cross-Compilation (`arduino-cli`, `BLUEPILL_F103C8`):** **0 compiler errors / 0 project compiler warnings**; the build prints one expected `LiquidCrystal I2C` library-architecture warning on the STM32 target (`37,836 B` Flash / `57%`, `1,952 B` RAM / `9%`).
- **Live Wokwi Simulation:** Baseline acceptance scenarios verified in VS Code Wokwi prior to ship-readiness refactoring; full re-verification across tickets `01–05` is scheduled in ticket `06` (see [docs/wokwi_verification.md](wokwi_verification.md)).
