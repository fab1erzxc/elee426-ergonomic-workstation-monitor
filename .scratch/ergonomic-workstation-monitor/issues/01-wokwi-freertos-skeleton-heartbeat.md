# 01 — Wokwi Circuit, FreeRTOS Skeleton & Live Heartbeat Telemetry

**What to build:** An end-to-end runnable baseline on the STM32F103C8 Blue Pill target inside the browser-based Wokwi simulator. When started, the full conflict-free hardware circuit initializes, three preemptive FreeRTOS tasks run on their Rate Monotonic periods, the green status LED signals system liveness, the 16x2 I2C LCD displays the initial `IDLE` header, and 115200 baud UART outputs a periodic heartbeat every 1000 ms, paired with a standalone host test harness verifying shared behavior across the logic seam.

**Blocked by:** None — can start immediately

**Status:** ready-for-human

- [x] Circuit definition connects all components on conflict-free STM32F103C8 pins: photoresistor AO (`PA0`), ultrasonic trigger (`PA4`) and echo (`PA1`), white lamp LED (`PA6`), green/red LEDs (`PB0`/`PB1`), piezo buzzer (`PB8`), pushbutton (`PB12`), I2C 16x2 LCD at `0x27` (`PB6`/`PB7`), and Serial Monitor (`PA9`/`PA10`)
- [ ] Project compiles and boots cleanly in browser Wokwi using STM32FreeRTOS without blocking delays in tasks or duplicate interrupt handler linker errors
- [ ] Three periodic FreeRTOS tasks execute via `vTaskDelayUntil` at Rate Monotonic priorities (100 ms High, 200 ms Medium, 500 ms Low) with mutex-protected shared state and event queue plumbing
- [ ] 16x2 I2C LCD displays initial `IDLE` status and UART prints `TICK=<ms>,STATE=IDLE,DIST=<cm>,LUX_ADC=<val>,PWM=<pct>,TMR=<sec>` every 1000 ms
- [x] Host test harness compiles and runs with `-Wall -Wextra` over the pure C logic boundary and passes baseline smoke checks

## Comments

- **2026-12-07 (Agent):** Implemented Wokwi circuit (`diagram.json`, `libraries.txt`), STM32FreeRTOS RMS sketch (`sketch.ino`), pure C logic modules (`config.h`, `types.h`, `fsm.c/.h`, `telemetry.c/.h`, `sensors.c/.h`, `actuators.c/.h`), and host TDD suite (`tests/test_baseline.c`). Host tests pass 4/4 under `gcc -std=c11 -Wall -Wextra -Werror -pedantic` and `clang` C/C++ syntax checks; `diagram.json` passed JSON validation and unique-pin verification. Runtime compilation and execution in browser Wokwi remain to be verified by the user.
- **2026-12-07 (Agent — Build Automation & Wokwi Runtime Gap):** Fixed Arduino prototype declaration order by moving `LcdRenderCache_t` into `telemetry.h` (`f88bf7e`). Added local STM32 build automation (`wokwi.toml`, `scripts/build_stm32.sh`, `build.ps1`) via `arduino-cli` (`STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8`, `STM32duino FreeRTOS@10.3.3`, `LiquidCrystal I2C@1.1.2`): compiles cleanly (`38780` B Flash / `2004` B RAM, `build/sketch.ino.bin` + `.elf`). During an interrupted browser Wokwi run, cloud compile succeeded and `OK` green LED (`PB0`) + `lcd1` green backlight turned on, **but LCD text remained blank and no Serial Monitor output appeared by `00:28`**. Likely root causes to investigate next in VS Code Wokwi (`F1 -> Wokwi: Start Simulator`): (1) `configASSERT` in `STM32FreeRTOS` `ARM_CM3/port.c` (`xPortStartScheduler()` NVIC `IPR` bit-count check on Wokwi `board-stm32-bluepill`), or (2) `Task_SensorAcquire` (`analogRead(PA0)` / `HardwareTimer` `TIM3`/`TIM4`) stalling before `Task_DisplayTelemetry` runs, or (3) `$serialMonitor` routing on `A9`/`A10`. If `STM32FreeRTOS` `ARM_CM3` stalls in Wokwi Blue Pill, apply `PRD.md` fallback (`SysTick` deterministic scheduler or `Nucleo-C031C6`).
