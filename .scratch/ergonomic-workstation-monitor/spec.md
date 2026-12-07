# Spec: Ergonomic Workstation Monitor with Proximity Sensing and Adaptive Lighting

Status: ready-for-agent

## Problem Statement

As a fourth-year student in ELEE426 (Embedded Systems), I need to design, implement, document, and defend a simulation-based term mini-project (worth 20% of the course grade) using an ARM Cortex-M3 microcontroller in Wokwi without complex local toolchain setup. At the same time, workstation users often slouch too close to their monitor, work under poorly matched ambient lighting, and skip regular breaks or leave desk lighting on when stepping away.

## Solution

Build an Ergonomic Workstation Monitor running in the browser-based Wokwi simulator on an STM32F103C8 (Blue Pill, ARM Cortex-M3) using FreeRTOS and clean modular Embedded C. The system continuously measures user distance via an ultrasonic sensor (HC-SR04 with hardware timer Input Capture), adapts desk lamp brightness via PWM from a photoresistor (ADC), runs a pushbutton-controlled Pomodoro focus timer (EXTI with debounce), enforces software low-power behavior when the user leaves, displays real-time status on an I2C 16x2 LCD and UART telemetry log, and delivers all academic documentation, proposal email, and defense materials aligned with the ELEE426 syllabus.

## User Stories

1. As a workstation user, I want the system to measure my distance from the monitor every 100 ms using the ultrasonic sensor, so that posture changes are detected promptly.
2. As a workstation user, I want single noisy ultrasonic readings and isolated echo timeouts filtered out by a 3-sample median filter, so that transient glitches do not trigger false posture alerts or sleep mode.
3. As a workstation user, I want a green status LED to remain lit when I sit within the healthy 45 cm to 110 cm posture zone, so that I have clear visual confirmation of good posture.
4. As a workstation user, I want the system to wait for a grace period (`T_POSTURE_GRACE`: 10 s normal, 3 s demo) when my distance stays below 45 cm before alerting, so that briefly leaning forward does not annoy me.
5. As a workstation user, I want posture violation alerts to work during both idle and active focus states while pausing reminders during breaks and sleep, so that I am coached only when sitting and working.
6. As a workstation user, I want the system to light the red LED and emit a short double-beep every 5 seconds during a posture violation, so that I notice my slouching even without looking at the LCD.
7. As a workstation user, I want the Pomodoro focus timer to continue running during a posture warning and automatically restore my prior state (`IDLE` or `WORK_FOCUS`) once I sit back within 45 cm to 110 cm, so that my focus session is not disrupted.
8. As a workstation user, I want the 110 cm to 120 cm range treated as a neutral hysteresis band that resets both posture and away counters while keeping the green LED on, so that leaning back slightly in my chair does not flicker between states.
9. As a workstation user, I want the system to enter low-power sleep if I stay farther than 120 cm (or produce repeated echo timeouts) continuously for `T_AWAY_TIMEOUT` (30 s normal, 8 s demo), so that desk energy is not wasted when I leave.
10. As a workstation user, I want the desk lamp PWM to fade to 0%, both status LEDs and buzzer to turn off, the LCD backlight to turn off displaying a sleep message, and any active focus timer to pause when entering low-power sleep, so that the workstation powers down cleanly.
11. As a workstation user, I want the system to wake immediately into the paused idle state (preserving remaining focus time) when I return closer than 110 cm or press the control button, so that I can resume my session deliberately once settled at my desk.
12. As a workstation user, I want the desk lamp brightness to adjust inversely to ambient room light measured on a 12-bit ADC every 100 ms, so that darker conditions produce brighter desk illumination.
13. As a workstation user, I want adaptive lamp control to include a small target hysteresis deadband (±2%) and smooth slew-rate ramping (at most ±5% change per control tick), so that ADC noise never causes distracting brightness flicker.
14. As a workstation user, I want adaptive lighting to operate uniformly across all awake states and force 0% output in low-power sleep, so that lighting behavior is predictable.
15. As a workstation user, I want a short button press (< 1.5 s) handled via hardware external interrupt with 50 ms software debouncing to start or pause the Pomodoro timer (`IDLE` <-> `WORK_FOCUS`) while preserving remaining seconds, so that I can pause and resume work anytime.
16. As a workstation user, I want a long button hold (>= 1.5 s) to trigger immediately upon reaching the threshold with a confirmation beep and reset the timer back to `IDLE`, so that I do not have to guess when to release the button.
17. As a workstation user, I want an audio alert and a transition to `BREAK_TIME` (5 min normal, 5 s demo) with a 1 Hz blinking green LED when the work focus interval finishes, so that I know it is time to rest.
18. As a workstation user, I want an audio alert and automatic transition back to `IDLE` ready for the next session when `BREAK_TIME` ends, so that the next work block only starts when I press the button.
19. As a workstation user, I want a 16x2 I2C LCD refreshed every 500 ms (and on state changes) showing the current state name, `MM:SS` countdown, distance in centimeters, and lamp brightness percentage, so that all key metrics are readable at a glance.
20. As a student presenter, I want periodic UART telemetry every 1000 ms plus immediate `[EVT]` transition logs at 115200 baud, so that I can prove real-time state transitions and sensor values during the live defense.
21. As a student presenter, I want a compile-time `DEMO_MODE` macro defaulted for fast demonstration alongside a runtime UART command to toggle between demo and normal timings without recompiling, so that I can demonstrate both modes effortlessly during Q&A.
22. As a student presenter, I want the entire circuit and firmware to open, compile, and simulate directly inside the browser on Wokwi without installing local embedded toolchains, so that the demo runs reliably on any machine.
23. As a course instructor evaluating ELEE426, I want the firmware to use an ARM Cortex-M3 target (STM32F103 Blue Pill), memory-mapped register/HAL operations, hardware EXTI, timer Input Capture, hardware PWM, ADC, I2C, UART, and preemptive FreeRTOS tasks ordered by Rate Monotonic Scheduling, so that all core syllabus objectives are demonstrated.
24. As a student submitting coursework, I want a concise English project proposal email ready to send to Dr. Hamagham Peter Ishaku before 2026-12-10, so that the project topic is approved on time.
25. As a student writing and defending the final project before 2026-12-28, I want complete technical documentation (Mermaid UML state diagram, architecture spec, hardware/software partitioning, UART/SPI/I2C selection comparison, RMS utilization and Gantt timeline, low-power/watchdog analysis) plus a concise defense cheat sheet, so that I can quickly prepare for the oral demo and questions.

## Implementation Decisions

- **Browser Wokwi Compatibility & Language Architecture**: Use the STM32F103C8 Blue Pill board definition for browser compilation in Wokwi, keeping a minimal framework entry wrapper (for cloud FreeRTOS/core initialization and core ISR callback routing) while implementing all application logic, state machine, filters, telemetry formatting, and peripheral drivers in modular Embedded C without C++ classes. Core drivers will avoid blocking delays (only a 10 us ultrasonic trigger pulse) and will avoid re-defining interrupt vector symbols already owned by the STM32 Arduino core, routing EXTI and timer Input Capture callbacks cleanly into C handlers.
- **Pin Assignment & Hardware Conflict Resolution**: Resolve pin conflicts present in the draft PRD for STM32F103C8:
  - Distance trigger (`GPIO Out`) on `PA4` and echo (`TIM2_CH2` hardware Input Capture) on `PA1`, freeing `PA9`/`PA10` for `USART1` Serial Monitor (`115200 8N1`).
  - Photoresistor analog output (`ADC1_IN0`) on `PA0`.
  - Desk lamp white LED (`TIM3_CH1` hardware PWM) on `PA6`.
  - Status LEDs (`GPIO Out`) on `PB0` (Green) and `PB1` (Red).
  - Piezo buzzer moved from `PB10` to `PB8` (`TIM4_CH3` hardware PWM) to provide independent hardware tone generation without timer remapping conflicts.
  - Control pushbutton (`GPIO In` with internal pull-up and `EXTI12`) on `PB12`.
  - 16x2 I2C LCD (`I2C1` at `0x27`) on `PB6` (`SCL`) and `PB7` (`SDA`).
- **Preemptive RTOS & Rate Monotonic Scheduling**: Use FreeRTOS (`STM32FreeRTOS`) with periodic tasks scheduled via `vTaskDelayUntil` and priorities strictly assigned by Rate Monotonic Scheduling:
  - `ISR_ButtonEXTI` (Aperiodic, hardware IRQ, < 0.1 ms): records edge timestamp, handles 50 ms debounce window, signals button event to control logic.
  - `Task_SensorAcquire` (Period 100 ms, WCET ~5 ms, High priority 3): triggers ultrasonic measurement, consumes non-blocking Input Capture pulse width, reads 12-bit LDR ADC, applies median-3 distance filter and 5-point EMA/moving average light filter, writes shared `SensorData_t` protected by a FreeRTOS mutex.
  - `Task_ControlFSM` (Period 200 ms, WCET ~2 ms, Medium priority 2): evaluates distance zones, hysteresis, long/short button actions, Pomodoro countdown, adaptive lamp slew-rate ramping, status LEDs, buzzer cadence, and emits transition events onto a FreeRTOS queue.
  - `Task_DisplayTelemetry` (Period 500 ms, WCET ~15 ms, Low priority 1): updates the 16x2 LCD every 500 ms (or immediately upon queued state transition), drains asynchronous `[EVT]` logs, emits periodic UART status every 1000 ms, and polls non-blocking UART RX for `DEMO`/`NORMAL` runtime mode switching.
  - Total CPU utilization $U = 5/100 + 2/200 + 15/500 = 0.09$ (9%), well below the 3-task Liu-Layland bound ($U \le 0.779$).
- **FSM State Model & Transitions**: Implement five primary states (`STATE_IDLE`, `STATE_WORK_FOCUS`, `STATE_POSTURE_WARNING`, `STATE_BREAK_TIME`, `STATE_LOW_POWER_SLEEP`) plus `prev_state` tracking so `STATE_POSTURE_WARNING` resumes the interrupted awake state (`IDLE` or `WORK_FOCUS`) upon returning to `45-110 cm`. Prototype state schema (derived from PRD and design review):

```text
SystemState_t: IDLE | WORK_FOCUS | POSTURE_WARNING | BREAK_TIME | LOW_POWER_SLEEP
DistanceZone_t: TOO_CLOSE (<45cm) | NORMAL (45..110cm) | HYSTERESIS (110..120cm) | AWAY (>120cm or timeout streak)
Transitions:
  IDLE <-> WORK_FOCUS          : button short press (preserves remaining work time)
  WORK_FOCUS -> BREAK_TIME     : work timer == 0 (beep, reset break timer)
  BREAK_TIME -> IDLE           : break timer == 0 (beep, reload work timer)
  WORK_FOCUS | BREAK_TIME -> IDLE : button long hold >= 1.5s (immediate beep + reload)
  IDLE | WORK_FOCUS -> POSTURE_WARNING : TOO_CLOSE for T_POSTURE_GRACE (save prev_state)
  POSTURE_WARNING -> prev_state        : NORMAL or HYSTERESIS
  Any awake -> LOW_POWER_SLEEP : AWAY for T_AWAY_TIMEOUT (pause timer, PWM=0%, LCD off)
  LOW_POWER_SLEEP -> IDLE      : distance < 110cm OR button EXTI wakeup
```

- **Software Low-Power Strategy (Wokwi Constraint)**: Because Wokwi's Blue Pill simulation does not implement STM32 hardware `PWR` Stop/Standby, `DMA`, `RTC`, or `IWDG` blocks, implement `LOW_POWER_SLEEP` at the system/software level: force lamp PWM to 0%, turn off status LEDs and LCD backlight, pause Pomodoro timer, throttle sensor acquisition cadence (e.g., polling every 1000 ms instead of 100 ms), and invoke `__WFI()` inside the FreeRTOS Idle Hook while documenting hardware `PWR`/`IWDG` limitations explicitly.
- **Modular Structure & Browser Tab Compatibility**: Organize firmware modules cleanly (`Configuration`, `Types`, `Sensors`, `Actuators`, `FSM`, `Telemetry`) plus a Wokwi circuit diagram, library manifest, and documentation artifacts covering: proposal email for Dr. Peter Ishaku, Mermaid UML state diagram, full architecture report (register map, HW/SW partitioning, UART/SPI/I2C comparison table, RMS math + Gantt chart, verification plan), and a bilingual defense cheat sheet.

## Testing Decisions

- **Testing Philosophy**: Tests must verify external observable behavior (state transitions, timing thresholds, filtered output values, lamp duty cycle curves, LED/buzzer commands, LCD lines, and UART event/telemetry strings) rather than internal helper functions or register layouts.
- **Modules Under Test**:
  - Pure C logic modules (`FSM`, `Sensors` filtering/distance classification, `Actuators` ramp/pattern logic, `Telemetry` formatting) tested across the single high-level logic/HAL seam via a host-compiled test harness feeding deterministic inputs and simulated `ms` timestamps.
  - Full firmware + circuit tested end-to-end across the Wokwi browser simulation seam covering all 5 acceptance scenarios from the PRD.
- **Prior Art**: Greenfield repository (only `PRD.md` and `Course outline.pdf` exist); no existing tests are present, so a lightweight standalone C test runner and documented Wokwi verification checklist will serve as the baseline test suite.

## Out of Scope

- Hardware STM32 `PWR` Stop/Standby register modes, `DMA`, `RTC`, and hardware `IWDG` watchdog execution (not simulated in Wokwi Blue Pill; covered conceptually in documentation for course completeness).
- Physical breadboard/PCB assembly, external 220V relay/MOSFET driver hardware, or cloud/Wi-Fi IoT dashboards.
- FPGA/Quartus Prime/SoPC RTL synthesis (only referenced conceptually if comparing HW/SW partitioning in documentation).
- Local-only build toolchains (`PlatformIO` / `STM32CubeIDE`) as a mandatory user dependency — the primary deliverable must compile and run directly in browser Wokwi.

## Further Notes

- **Course Deadlines**: Topic approval email due **2026-12-10** to `Peter.ishaku@final.edu.tr`; final mini-project presentation and defense due **2026-12-28**.
- **Wokwi Component Naming**: Use verified Wokwi identifiers (`board-stm32-bluepill`, `wokwi-hc-sr04`, `wokwi-photoresistor-sensor`, `wokwi-lcd1602` in I2C mode at `0x27`, `wokwi-buzzer`, `wokwi-pushbutton`, `wokwi-led`) when authoring the circuit configuration.
