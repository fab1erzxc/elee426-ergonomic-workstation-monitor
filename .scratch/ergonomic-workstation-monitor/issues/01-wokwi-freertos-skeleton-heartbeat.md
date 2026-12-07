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
