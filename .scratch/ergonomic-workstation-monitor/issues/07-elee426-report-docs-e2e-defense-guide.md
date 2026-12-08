# 07 — ELEE426 Architecture Report, RMS/UML Docs, Wokwi E2E Check & Defense Cheat Sheet

**What to build:** Complete academic documentation, verification evidence, and oral defense preparation package for the December 28 submission: a valid Mermaid UML state diagram, a comprehensive architecture report aligned with all ELEE426 syllabus topics, a reproducible Wokwi browser end-to-end verification checklist across all acceptance criteria, and a concise defense cheat sheet for quick study before presentation.

**Blocked by:** 05 — Away Detection, Software Low-Power Sleep & Multi-Source Wakeup

**Status:** resolved (2026-12-08)

- [x] Mermaid UML state diagram accurately models all five states, `prev_state` posture restoration, timer transitions, and sleep/wakeup paths
- [x] Architecture report covers Cortex-M3 (`STM32F103`) memory-mapped peripheral usage, verified conflict-free pinout, HW/SW partitioning, UART vs SPI vs I2C comparison table, FreeRTOS task sync (mutex/queue/EXTI ISR), Rate Monotonic Scheduling math ($U = 9\% \le 0.779$) with Gantt timeline, and Wokwi simulator limitations (`PWR`, `DMA`, `RTC`, `IWDG`)
- [x] Reproducible Wokwi end-to-end verification guide walks step-by-step through all 5 PRD acceptance criteria (posture alert in 3 s, inverse adaptive PWM, short/long button press, sleep after 8 s away, UART/LCD outputs)
- [x] Defense cheat sheet summarizes what to demonstrate live on screen and gives crisp 2–3 sentence answers to likely instructor questions on EXTI, Input Capture, PWM, ADC, I2C, FSM, and FreeRTOS RMS

## Comments

- **2026-12-08 (Agent — handoff; tickets 01–06 resolved, ticket 07 unblocked):**
  - **Read in order:** `spec.md` → `PRD.md` → `docs/adr/0001-systick-scheduler-fallback.md` → `docs/adr/0002-exti-plus-tim2-echo-capture.md` → `docs/adr/0003-exti10-sw-uart-rx-9600.md` → `config.h` → `types.h` → `scheduler.h/.c` → `sensors.h/.c` → `actuators.h/.c` → `fsm.h/.c` → `telemetry.h/.c` → `sketch.ino` → `diagram.json` → `wokwi.toml`.
  - **Live-verified firmware baseline (`393e1e0`):**
    - Host tests pass `39/39` (`test_baseline` 4/4, `test_scheduler` 7/7, `test_posture` 10/10, `test_lighting` 7/7, `test_pomodoro` 7/7, `test_sleep` 4/4 via `.\build.ps1` under `-std=c11 -Wall -Wextra -Werror -pedantic`).
    - STM32F103C8 Blue Pill firmware compiles cleanly (`36944` B Flash / 56%, `1940` B RAM / 9%, `build/sketch.ino.bin`).
    - All firmware tickets (`01`–`05`) verified live in Wokwi: RMS cooperative scheduler (`100/200/500 ms`), `EXTI1`+`TIM2` echo capture + median-3 + posture grace/double-beep, 5-pt LDR + ±2% deadband + ±5%/200 ms slew PWM lamp, `EXTI12` Pomodoro timer + `BREAK_TIME` 1 Hz blink, `EXTI10` 9600-baud SW UART RX (`DEMO`/`NORMAL`/`TOGGLE`), and away timeout (`8 s`/`30 s`) + `SLEEP MODE` LCD + `1000 ms` sensor throttle + `__WFI()` + `< 110 cm` / `EXTI12` wakeup preserving `TMR`.
  - **Accuracy rules for docs & defense guide:**
    - Document the three verified Wokwi `board-stm32-bluepill` deviations explicitly alongside the syllabus design: (1) `ADR-0001`: deterministic SysTick RMS cooperative scheduler instead of `STM32FreeRTOS` (reference sketch preserved at commit `3316dbb`), (2) `ADR-0002`: `EXTI1` on `PA1` + `TIM2->CNT` 1 MHz counter instead of `TIM2_CH2` Input Capture, (3) `ADR-0003`: `EXTI10` + `micros()` 9600-baud SW UART RX decoder alongside `115200` baud TX (`PA9`).
    - Document software low-power (`__WFI()` in `loop()`, `1000 ms` sensor throttle, `PWM=0%`, LCD backlight off) vs hardware `PWR`/`DMA`/`RTC`/`IWDG` limitations.
    - Check `git status`: note `06-elee426-topic-proposal-email.md` and `docs/proposal_email.md` may still sit uncommitted in the working tree unless already committed by the user.

- **2026-12-08 (Agent — Ticket 07 resolved & project finalized):**
  - Created [docs/fsm_diagram.mmd](../../../docs/fsm_diagram.mmd) modeling all five FSM states (`STATE_IDLE`, `STATE_WORK_FOCUS`, `STATE_POSTURE_WARNING`, `STATE_BREAK_TIME`, `STATE_LOW_POWER_SLEEP`), `prev_state` posture restoration, timer continuity/break transitions, long-hold resets, and away sleep/multi-source wakeup paths.
  - Created [docs/architecture.md](../../../docs/architecture.md) covering the system block diagram, conflict-free STM32F103C8 pinout, Cortex-M3 memory map, modular C architecture & filters, UART vs SPI vs I2C table, RMS schedulability proof ($U = 9\% \le 77.98\%$) with `0–500 ms` hyperperiod timeline, FreeRTOS sync vs `ADR-0001` fallback, HW/SW & SoPC partitioning, software low-power vs `PWR`/`DMA`/`RTC`/`IWDG`, and `ADR-0001`/`0002`/`0003`.
  - Created [docs/wokwi_verification.md](../../../docs/wokwi_verification.md) (reproducible step-by-step runbook for all 5 PRD acceptance criteria) and [docs/defense_guide.md](../../../docs/defense_guide.md) (live demo script + 8 Q&A answers).
  - Added root [README.md](../../../README.md); verified `39/39` host C tests (`-std=c11 -Wall -Wextra -Werror -pedantic`), `build/sketch.ino.bin` (`36,944 B` Flash / `1,940 B` RAM), and `diagram.json` JSON validity. **Status: resolved**.
