# Ergonomic Workstation Monitor (`ELEE426` Term Mini-Project)

Simulation-based Embedded C system on **STM32F103C8** (Blue Pill, ARM Cortex-M3) in **Wokwi**, featuring ultrasonic posture monitoring (`HC-SR04`), adaptive ambient lighting (`LDR` + hardware `PWM`), a pushbutton-controlled Pomodoro focus timer (`EXTI12`), software low-power sleep (`__WFI()`), `16x2` I2C LCD display, and `UART` telemetry under a Rate Monotonic (`100 / 200 / 500 ms`) scheduler.

## Quick Start

### Run Host Unit Tests & Cross-Compile STM32 Firmware

**Requires:** a WSL distribution named `Ubuntu` with `gcc` and `arduino-cli` (plus the `STMicroelectronics:stm32` core), and the VS Code Wokwi extension for the local simulator. `build/` is a gitignored artifact directory, so run the build once before starting the simulator.

```powershell
.\build.ps1
```

- Runs `39` host C tests under `gcc -std=c11 -Wall -Wextra -Werror -pedantic` (`tests/`).
- Builds STM32F103C8 firmware via `arduino-cli` (`build/sketch.ino.bin`, `build/sketch.ino.elf`).

### Simulate in Wokwi

- **VS Code Wokwi Extension:** Open the workspace and run **Command Palette -> `Wokwi: Start Simulator`** (uses [wokwi.toml](wokwi.toml) and [diagram.json](diagram.json)).
- **Browser Wokwi:** Create an STM32 Blue Pill project and copy [diagram.json](diagram.json), [libraries.txt](libraries.txt), [sketch.ino](sketch.ino), and all `.h`/`.c` modules.

## Repository Structure

| Path | Purpose |
| --- | --- |
| [sketch.ino](sketch.ino) | Arduino/STM32 HAL entry point, ISRs (`EXTI1`, `EXTI10`, `EXTI12`, `TIM2`), RMS task wiring |
| [config.h](config.h) / [types.h](types.h) | Pin map, RMS periods, ergonomic/timing thresholds, `DEMO_MODE`, shared types |
| [scheduler.h](scheduler.h) / [scheduler.c](scheduler.c) | Deterministic `SysTick`/`millis()` RMS cooperative scheduler (`ADR-0001`) |
| [sensors.h](sensors.h) / [sensors.c](sensors.c) | Ultrasonic `us -> cm`, median-3 filter, 5-point LDR moving average |
| [actuators.h](actuators.h) / [actuators.c](actuators.c) | Inverse LDR->PWM map, `±2%` deadband, `±5%` slew limiter, posture double-beep |
| [fsm.h](fsm.h) / [fsm.c](fsm.c) | 50 ms button debouncer, distance zone classifier, 5-state FSM & Pomodoro timer |
| [telemetry.h](telemetry.h) / [telemetry.c](telemetry.c) | LCD/UART formatters, `DEMO`/`NORMAL`/`TOGGLE` parser, `9600`-baud `EXTI10` SW RX (`ADR-0003`) |
| [tests/](tests/) | Standalone C host test suite (`39/39` passing across 6 test binaries) |
| [diagram.json](diagram.json) / [wokwi.toml](wokwi.toml) | Wokwi Blue Pill circuit definition and local simulator configuration |

## Documentation & ADRs

- [CONTEXT.md](CONTEXT.md) — Domain glossary: states, distance zones, modules, timing profiles, sleep vocabulary
- [docs/architecture.md](docs/architecture.md) — Full ELEE426 architecture report, memory map, comms comparison, RMS math & timeline, HW/SW partitioning, and Wokwi deviations
- [docs/fsm_diagram.mmd](docs/fsm_diagram.mmd) — Mermaid UML state diagram covering all 5 states, `prev_state` recovery, and sleep/wakeup paths
- [docs/wokwi_verification.md](docs/wokwi_verification.md) — Reproducible step-by-step Wokwi end-to-end verification runbook, plus the documented claims ledger
- [docs/defense_guide.md](docs/defense_guide.md) — Live demo checklist & oral defense Q&A cheat sheet
- [docs/proposal_email.md](docs/proposal_email.md) — Topic proposal email for Dr. Hamagham Peter Ishaku (due Dec 10)
- [docs/roadmap.md](docs/roadmap.md) — What is being fixed before the defense, what is deferred, and what is deliberately out of scope
- **Architecture Decision Records:**
  - [docs/adr/0001-systick-scheduler-fallback.md](docs/adr/0001-systick-scheduler-fallback.md)
  - [docs/adr/0002-exti-plus-tim2-echo-capture.md](docs/adr/0002-exti-plus-tim2-echo-capture.md)
  - [docs/adr/0003-exti10-sw-uart-rx-9600.md](docs/adr/0003-exti10-sw-uart-rx-9600.md)
