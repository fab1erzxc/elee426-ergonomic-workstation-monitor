# 07 — ELEE426 Architecture Report, RMS/UML Docs, Wokwi E2E Check & Defense Cheat Sheet

**What to build:** Complete academic documentation, verification evidence, and oral defense preparation package for the December 28 submission: a valid Mermaid UML state diagram, a comprehensive architecture report aligned with all ELEE426 syllabus topics, a reproducible Wokwi browser end-to-end verification checklist across all acceptance criteria, and a concise defense cheat sheet for quick study before presentation.

**Blocked by:** 05 — Away Detection, Software Low-Power Sleep & Multi-Source Wakeup

**Status:** ready-for-agent

- [ ] Mermaid UML state diagram accurately models all five states, `prev_state` posture restoration, timer transitions, and sleep/wakeup paths
- [ ] Architecture report covers Cortex-M3 (`STM32F103`) memory-mapped peripheral usage, verified conflict-free pinout, HW/SW partitioning, UART vs SPI vs I2C comparison table, FreeRTOS task sync (mutex/queue/EXTI ISR), Rate Monotonic Scheduling math ($U = 9\% \le 0.779$) with Gantt timeline, and Wokwi simulator limitations (`PWR`, `DMA`, `RTC`, `IWDG`)
- [ ] Reproducible Wokwi end-to-end verification guide walks step-by-step through all 5 PRD acceptance criteria (posture alert in 3 s, inverse adaptive PWM, short/long button press, sleep after 8 s away, UART/LCD outputs)
- [ ] Defense cheat sheet summarizes what to demonstrate live on screen and gives crisp 2–3 sentence answers to likely instructor questions on EXTI, Input Capture, PWM, ADC, I2C, FSM, and FreeRTOS RMS
