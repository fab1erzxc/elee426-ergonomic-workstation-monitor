# ELEE426 Term Mini-Project Topic Proposal Email

- **To:** `Peter.ishaku@final.edu.tr`
- **Recipient:** Asst. Prof. Dr. Hamagham Peter Ishaku
- **Deadline:** 2026-12-10
- **Subject:** `ELEE426 Term Mini-Project Topic Proposal: Ergonomic Workstation Monitor`

---

Dear Dr. Ishaku,

I would like to propose the following topic for my ELEE426 Term Mini-Project: **Ergonomic Workstation Monitor with Proximity Sensing and Adaptive Lighting**.

To address poor desk posture, unadjusted ambient lighting, and missed work breaks, this system monitors user proximity, ambient light, and Pomodoro focus intervals in real time using an STM32F103 (ARM Cortex-M3) simulated in Wokwi. The embedded C firmware integrates memory-mapped GPIO, hardware EXTI with debouncing, timer Input Capture for ultrasonic sensing, 12-bit ADC acquisition, hardware PWM lamp and buzzer control, I2C LCD status output, and UART telemetry within a five-state FSM supporting low-power sleep. The software is decomposed into periodic tasks (100 ms, 200 ms, and 500 ms) prioritized under Rate Monotonic Scheduling (RMS) and FreeRTOS task-architecture principles, accompanied by RMS schedulability analysis and hardware-software partitioning documentation.

Please let me know if this topic is approved for the December 28 final submission.

Best regards,
Makar Derkach
<Student ID>
