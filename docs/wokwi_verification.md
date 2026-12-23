# Wokwi End-to-End Verification Guide

This reproducible runbook verifies all five acceptance criteria from `PRD.md` on the STM32F103C8 (`board-stm32-bluepill`) circuit in Wokwi (`DEMO_MODE = 1` default: `25 s` work, `5 s` break, `3 s` posture grace, `8 s` away timeout).

---

## Prerequisites & Launch

### Option A — Local Build + VS Code Wokwi Extension (Recommended)

1. Run the host C test suite and STM32 cross-compile (uses the pinned `STMicroelectronics:stm32@3.1.0` core and `LiquidCrystal I2C@1.1.2` library in [sketch.yaml](../sketch.yaml); pass `-WslDistro <name>` if your WSL distro is not `Ubuntu`):
   ```powershell
   .\build.ps1
   ```
   Expected result: `54/54` host tests pass (`test_baseline` 5, `test_scheduler` 7, `test_posture` 13, `test_lighting` 7, `test_pomodoro` 13, `test_sleep` 9) and the gitignored build artifacts `build/sketch.ino.bin` and `build/sketch.ino.elf` compile cleanly.
2. Open the repository in VS Code and launch **Command Palette -> `Wokwi: Start Simulator`** (uses `wokwi.toml` -> `build/sketch.ino.bin` and `diagram.json`).

### Option B — Browser Wokwi (Zero Local Toolchain)

1. Open a new **STM32 Blue Pill** project in browser Wokwi.
2. Copy `diagram.json`, `libraries.txt`, `sketch.ino`, and all `.h` / `.c` modules (`config.h`, `types.h`, `scheduler.h/.c`, `echo_capture.h/.c`, `sensors.h/.c`, `actuators.h/.c`, `pomodoro.h/.c`, `fsm.h/.c`, `telemetry.h/.c`) into project tabs.
3. Click **Start the Simulation**.

---

## Acceptance Criterion 1 — Clean Boot, Wiring & Heartbeat Telemetry

1. Keep `us1` at a normal sitting distance (`70 cm`) and `ldr1` at default (`500 lux`).
2. **Expected Serial Monitor (`115200 baud`):**
   ```text
   [BOOT] 01 serial-ready @115200
   [BOOT] 02 lcd-ok
   [BOOT] 03 gpio-ok
   [BOOT] 04 timers-ok (PWM + TIM2/EXTI1 echo + EXTI12 btn)
   [BOOT] 05 scheduler-ready (3 RMS tasks: 100/200/500 ms)
   [RUN] task=SensorAcquire first iteration
   [RUN] task=ControlFSM first iteration
   [RUN] task=DisplayTelemetry first iteration
   TICK=...,STATE=IDLE,DIST=0,LUX_ADC=1001,PWM=5,TMR=25
   TICK=...,STATE=IDLE,DIST=70,LUX_ADC=1001,PWM=24,TMR=25
   ```
   The very first UART line at boot shows `DIST=0,PWM=5` (before the first ultrasonic echo completes and while lamp slew ramps from `0%`), settling quickly to `DIST=70,PWM=24`. Confirm `TICK=...` prints steadily at `1000 ms` intervals with zero wiring/compile errors.
3. **Expected Hardware / LCD:**
   - Green LED (`led_green`, `PB0`) is **ON**; Red LED (`led_red`, `PB1`) is **OFF**.
   - LCD (`lcd1`, `0x27`) backlight is **ON**, displaying:
     - Row 1: `IDLE     00:25`
     - Row 2: `D:070cm L:024%`

---

## Acceptance Criterion 2 — Posture Monitoring (`< 45 cm` Grace, Alert & Recovery)

1. Drag the `us1` distance slider below `45 cm` (e.g., `25–30 cm`).
2. **During `0–3 s` (`T_POSTURE_GRACE`):**
   - State remains `IDLE`, Green LED remains **ON**, no buzzer sound.
   - *(Optional spike check)*: briefly flicking `< 45 cm` for `< 3 s` and returning to `70 cm` resets the grace timer without alerting.
3. **After `3 s` continuous `< 45 cm`:**
   - Serial prints `[EVT] FSM: IDLE -> POSTURE_WARNING (POSTURE_GRACE_EXPIRED)`.
   - LCD Row 1 changes to `POSTURE! 00:25`, Row 2 shows `D:030cm L:024%`.
   - Green LED turns **OFF**, Red LED (`led_red`, `PB1`) turns **ON**.
   - Piezo buzzer (`bz1`, `PB8`) emits a short **double-beep** (`2 x 180 ms`) immediately and repeats every `5 s`.
4. **Recovery & Neutral Hysteresis:**
   - Drag `us1` to `115 cm` (`111–120 cm` neutral band) or `70 cm` (`45–110 cm`).
   - Serial immediately prints `[EVT] FSM: POSTURE_WARNING -> IDLE (POSTURE_RECOVERED)`.
   - Red LED turns **OFF**, buzzer stops, Green LED turns **ON**, LCD restores `IDLE     00:25`.

---

## Acceptance Criterion 3 — Inverse Adaptive Lighting (ADC + Deadband + Slew PWM)

1. Keep `us1` at `70 cm` (`IDLE`).
2. Drag `ldr1` slider to **Dark** (`0.1–1 lux`, `LUX_ADC >= 3950`):
   - Observe `PWM` ramping smoothly upward in `5%` steps per `200 ms` control tick (`24 -> 49 -> 74 -> 99 -> 100` across `1000 ms` UART samples).
   - White lamp LED (`led_lamp`, `PA6`) reaches full brightness; LCD Row 2 shows `L:100%`.
3. Drag `ldr1` slider to **Bright** (`10,000+ lux`, `LUX_ADC <= 60`):
   - Observe `PWM` ramping smoothly downward in `5%` steps (`100 -> 75 -> 50 -> 25 -> 0`).
   - `led_lamp` fades out cleanly; LCD Row 2 shows `L:000%`.
4. Return `ldr1` to mid-range (`~500 lux`): small slider nudges within `±2%` target duty hold `PWM` steady without flicker.

---

## Acceptance Criterion 4 — Pomodoro Timer (`EXTI12`), Runtime Toggle & Low-Power Sleep

### 4A. Short Press Start/Pause, Posture Continuity & Break Cycle

1. Press `btn1` (`PB12`) briefly (`< 1.5 s`):
   - Serial logs `[EVT] BTN: SHORT_PRESS` and `[EVT] FSM: IDLE -> WORK_FOCUS (SHORT_PRESS_START)`.
   - LCD shows `WORK     00:25` counting down (`24`, `23`, ...).
2. Press `btn1` briefly again to pause (`WORK_FOCUS -> IDLE (SHORT_PRESS_PAUSE)`, `TMR` preserved); press once more to resume.
3. While in `WORK_FOCUS`, slide `us1` `< 45 cm` for `3 s`:
   - Enters `POSTURE_WARNING`, **countdown `TMR` keeps decrementing** on LCD/UART.
   - Return `us1` to `70 cm` -> automatically restores `WORK_FOCUS` (`POSTURE_RECOVERED`).
4. Let `WORK_FOCUS` reach `00:00`:
   - Buzzer sounds a `400 ms` chime; Serial logs `[EVT] FSM: WORK_FOCUS -> BREAK_TIME (WORK_COMPLETED)`.
   - LCD shows `BREAK    00:05`; Green LED blinks at `1 Hz`, sampled on the `200 ms` control tick (`~600 ms` ON / `~400 ms` OFF).
   - After `5 s`, buzzer chimes `400 ms` and FSM logs `[EVT] FSM: BREAK_TIME -> IDLE (BREAK_COMPLETED)` (`00:25`).

### 4B. Immediate `1.5 s` Long-Hold Reset

1. Start `WORK_FOCUS` (`btn1` short press) and let it tick down (e.g., `00:18`).
2. Press and **hold** `btn1` for `>= 1.5 s`:
   - Immediately at `1.5 s` (before releasing if held), buzzer chimes `400 ms`, Serial logs `[EVT] BTN: LONG_HOLD (reset)` and `[EVT] FSM: WORK_FOCUS -> IDLE (LONG_HOLD_RESET)`, and `TMR` reloads to `00:25`.

### 4C. Runtime UART Mode Toggle (`9600`-baud `EXTI10` RX)

1. In the Serial Monitor input box, type `NORMAL` and press **Enter**:
   - Serial logs `[EVT] MODE=NORMAL,TMR=1500`; `TMR` updates to `1500` (`25:00` on LCD).
2. Type `DEMO` and press **Enter**:
   - Serial logs `[EVT] MODE=DEMO,TMR=25`; `TMR` returns to `25` (`00:25` on LCD).

### 4D. Away Detection (`8 s`), Software Low-Power Sleep & Multi-Source Wakeup

1. Start `WORK_FOCUS` (note remaining `TMR`, e.g., `00:20`).
2. Drag `us1` `> 120 cm` (e.g., `150 cm`) and wait `8 s` (`T_AWAY_TIMEOUT` in demo mode) — or drag `< 45 cm` for `3 s` to enter `POSTURE_WARNING` first and then `> 120 cm` (red LED and buzzer silence on the very next `200 ms` control tick while the `8 s` away timer keeps running):
   - Serial logs `[EVT] FSM: WORK_FOCUS -> LOW_POWER_SLEEP (AWAY_TIMEOUT)` and `[EVT] ENTER_LOW_POWER`.
   - `led_lamp` ramps smoothly down at `5%/200 ms` (`<= 4 s`) to `PWM=0%` and stays `0%`; `led_green`, `led_red`, and `bz1` turn **OFF**.
   - LCD backlight turns **OFF** and Row 1 displays `SLEEP MODE 00:12` (paused `TMR` preserved).
3. Drag `us1` into the `111–120 cm` hysteresis band (e.g., `115 cm`) for several seconds:
   - System stays in `LOW_POWER_SLEEP`; `TICK=...` continues every `1000 ms`, confirming `__WFI()` wakes cleanly on `SysTick` without stalling.
4. **Wakeup Path 1 (Proximity `<= 110 cm`):** Drag `us1` to `70 cm` (or `110 cm`) -> wakes within one `1000 ms` sleep sensor poll plus one `200 ms` control tick (even after a timeout streak); Serial logs `[EVT] FSM: LOW_POWER_SLEEP -> IDLE (PROXIMITY_WAKE)` and `[EVT] WAKEUP: PROXIMITY`; LCD backlight, Green LED, and adaptive `PWM` restore with `TMR` still paused at `00:12`.
5. **Wakeup Path 2 (Button `EXTI12`):** Trigger sleep again (even while `us1` remains `> 120 cm`), then press `btn1` -> Serial logs `[EVT] BTN: SHORT_PRESS`, `[EVT] FSM: LOW_POWER_SLEEP -> IDLE (BUTTON_WAKE)`, `[EVT] WAKEUP: BUTTON`, restoring paused `IDLE`.

---

## Acceptance Criterion 5 — Academic Artifacts Check

Confirm the following files exist and are consistent with `config.h` / `fsm.c` / `sketch.ino`:
- [docs/proposal_email.md](proposal_email.md) — ready-to-send email to `Peter.ishaku@final.edu.tr` (due Dec 10)
- [docs/fsm_diagram.mmd](fsm_diagram.mmd) — Mermaid UML state diagram
- [docs/architecture.md](architecture.md) — Full ELEE426 architecture, pinout, memory map, comms table, RMS math, HW/SW partitioning, and Wokwi deviations
- [docs/defense_guide.md](defense_guide.md) — Live demo script & oral Q&A cheat sheet

---

## Documented Claims Ledger

Every checkable claim in the docs is verified with the command below. Re-run this table before submission; if a row fails, the document is wrong, not the code.

| Claim | Check | Expected | Verified |
| --- | --- | --- | --- |
| Host suite passes | `make -C tests test` | `Failed: 0` in all six binaries; 54 tests total (5/7/13/7/13/9) | 2026-12-23 |
| Firmware footprint | `./scripts/build_stm32.sh` | `38008` B Flash (57%), `1952` B RAM (9%) | 2026-12-23 |
| Compiler warnings | same build | no compiler warnings; one expected `LiquidCrystal I2C` library-architecture warning on the STM32 target | 2026-12-23 |
| Reference RTOS commit | `git show 3316dbb:sketch.ino \| grep -c xSemaphoreCreateMutex` | `1` — and `0` for `xSemaphoreGiveFromISR` | 2026-12-10 |
| Echo capture mechanism | ADR-0002 + the echo-pin comment in `config.h` | `EXTI1` + `TIM2->CNT` at 1 MHz, not Input Capture | 2026-12-10 |
| Command reception | ADR-0003 | software 9600 RX on `EXTI10`; 115200 TX on `USART1` | 2026-12-10 |
| Break blink duty | `BREAK_BLINK_*` in `config.h` + the 200 ms control tick | 1 Hz; observed `~600/400 ms`, not 50/50 | 2026-12-10 |
| `millis()` wraparound | `test_scheduler_handles_uint32_wraparound_without_burst_or_stall` | passes | 2026-12-10 |
| Posture away silence | `test_fsm_away_during_posture_warning_silences_alert_and_sleeps` | red LED & buzzer off on next tick; away sleep still fires | 2026-12-10 |
| Single-poll sleep wakeup | `test_sensors_and_fsm_wake_on_first_valid_poll_after_timeout_streak` | wakes on 1st valid poll + 1 control tick after timeouts | 2026-12-10 |
| Sleep lamp ramp | `test_fsm_sleep_entry_ramps_lamp_to_zero_within_4s_and_stays_zero` | `5%/200 ms` slew to `0%` within `4 s`, then stays `0%` | 2026-12-10 |
