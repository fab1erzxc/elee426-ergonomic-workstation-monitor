# Deterministic SysTick scheduler instead of preemptive FreeRTOS in Wokwi

Status: accepted (2026-12-07)

The spec's ideal — preemptive `STM32FreeRTOS` (ARM_CM3) — demonstrably cannot start on the Wokwi Blue Pill emulator: an instrumented run pinned the failure to the kernel NVIC priority-bit probe inside `xPortStartScheduler()` (`port.c:302/311`) and to the SVC-based first-task start never dispatching (execution falls into `prvTaskExitError`, `port.c:202`); Wokwi implements neither `BASEPRI` nor `PRIMASK`-blocked SysTick (corroborated by [BCA182-RoomMonitor](https://github.com/Joal0816/BCA182-RoomMonitor) limitations L-07/L-08). We therefore replaced the kernel with a deterministic cooperative scheduler (`scheduler.c`, TDD'd in `tests/test_scheduler.c`) that keeps the same Rate Monotonic task set — 100/200/500 ms registered shortest-period-first — on the Cortex-M3 Blue Pill, so the RMS utilization analysis in the spec stays valid.

## Considered Options

- **A (chosen): SysTick cooperative scheduler on Blue Pill** — preserves the Cortex-M3 target (explicit syllabus requirement) and the in-browser Wokwi deliverable; scheduling deviation documented here and in ticket 01.
- **B: Nucleo-C031C6 + `STM32FreeRTOS` ARM_CM0** — preserves preemptive FreeRTOS but abandons Cortex-M3, weakening the syllabus fit.
- **C: Further Wokwi emulator probing (SVC/PRIMASK/VTOR dumps)** — unbounded iterations against a closed-source emulator that already proved hostile to the kernel's startup path.

## Consequences

- Single execution context: mutex/queue plumbing is unnecessary; FSM `[EVT]` transition logs are emitted inline from the control slot.
- The FreeRTOS reference sketch and the assert-trap triage tooling are preserved in git history (commit `3316dbb`) as evidence for the ELEE426 report and defense Q&A — do not "restore" FreeRTOS in `sketch.ino` without reopening this ADR.
- `millis()` uint32 wraparound (~49.7 days) is handled via signed difference `(int32_t)(now_ms - next_run_ms)` in `scheduler.c` (valid for task periods up to `INT32_MAX` ms).
