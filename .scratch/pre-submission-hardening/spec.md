# Spec: Pre-Submission Hardening & Defense Prep (ELEE426)

Status: ready-for-agent

> **Golden Rule — DO NOT BREAK WHAT ALREADY WORKS:**
> The current codebase at `067b3bc` passes all **39/39** host C tests and has been verified live in Wokwi across all 5 acceptance criteria (tickets `01`–`05` in `.scratch/ergonomic-workstation-monitor/`). Every change in this spec must be **minimal, surgical, and strictly non-regressive**. Do **not** refactor working modules, do **not** change pinouts or timing constants, and do **not** touch `ADR-0001`, `ADR-0002`, or `ADR-0003`.

## Problem Statement

An end-to-end audit (architecture, security/hardening, and adversarial docs-vs-code interrogation) of the Ergonomic Workstation Monitor found two real FSM edge-case bugs, several low-risk firmware/parser hardening gaps, a non-portable local path in the Windows build script, and minor contradictions between the code and the submission documentation. Left unaddressed, these could cause subtle demo glitches or tough follow-up questions during the December 28, 2026 ELEE426 oral defense.

## Solution

Apply a focused, minimal-risk pre-submission pass that fixes the two FSM bugs, hardens the UART parser/SW RX decoder and STM32 timer/ISR paths, enables stricter host-test compiler warnings, makes the Windows build script portable, and synchronizes submission docs and oral-defense Q&A notes—without altering the verified architecture, pinout, or Wokwi workarounds (`ADR-0001`–`ADR-0003`).

## Non-Regression Invariants (MUST STAY TRUE)

1. **All 39 existing host tests continue to pass** (with the single intentional test update in `tests/test_sleep.c` where `110 cm` changes from "must not wake" to "must wake"; `111 cm`, `115 cm`, and invalid distance must still NOT wake).
2. **Pin map unchanged:** `diagram.json` and `config.h` pin assignments (`PA0`, `PA1`, `PA4`, `PA6`, `PA9`, `PA10`, `PB0`, `PB1`, `PB6`, `PB7`, `PB8`, `PB12`) must remain identical.
3. **Wokwi workarounds preserved:**
   - `ADR-0001`: Cooperative SysTick/`millis()` RMS scheduler (`100 / 200 / 500 ms`). Do not re-enable FreeRTOS.
   - `ADR-0002`: `EXTI1` (`CHANGE`) + `TIM2->CNT` (`1 MHz`) echo capture. Do not switch back to `TIM2_CH2` Input Capture.
   - `ADR-0003`: `EXTI10` + `micros()` 9600-baud software UART RX alongside `115200` TX. Do not remove `EXTI10`.
4. **Core timing & control behavior unchanged:** `DEMO_MODE` (`25 s` work / `5 s` break / `3 s` posture grace / `8 s` away), `NORMAL` (`25 min` / `5 min` / `10 s` / `30 s`), inverse LDR->PWM curve, `±2%` deadband, `±5%` slew limiter, `50 ms` debounce, `1.5 s` long hold, `5 s` double-beep cadence.
5. **Untouched files:** Do not modify `scheduler.c`, `scheduler.h`, `sensors.c`, `sensors.h`, `actuators.c`, `actuators.h`, `types.h`, `diagram.json`, `wokwi.toml`, `libraries.txt`, `scripts/build_stm32.sh`, `docs/proposal_email.md`, `Course outline.pdf`, or `.scratch/ergonomic-workstation-monitor/`.
6. **Clean diff discipline:** Small, targeted edits only. Verify `git diff` line-by-line before committing.

## User Stories

1. As a workstation user, I want waking from sleep after stepping away during a break to reload a full work session duration, so that my next focus interval does not start with leftover break time.
2. As a workstation user, I want returning to the exact outer edge of the normal sitting zone (`110 cm`) to wake the monitor from sleep, so that wakeup matches the documented `45–110 cm` normal zone consistently.
3. As a workstation user, I want malformed or control-byte-injected serial commands (including embedded `NUL` bytes) to be rejected cleanly, so that corrupted UART frames never trigger unintended mode switches.
4. As a workstation user, I want short electrical glitches or extreme interval wraps on the software UART RX decoder to abort the frame safely, so that noise cannot corrupt incoming commands.
5. As a developer running the system on hardware or Wokwi, I want telemetry formatting to fail cleanly instead of reporting truncated lengths, so that serial output stays well-formed.
6. As a developer running the system on real STM32F103 hardware, I want `TIM2` counter wrap flags and `EXTI1` echo edges resolved without a cross-ISR race and with aligned NVIC priorities, so that ultrasonic pulses are neither falsely dropped nor spoofed across the 65 ms wraparound.
7. As a developer, I want timer allocation failures during boot to be caught before dereferencing timer handles, so that the MCU fails safely with an error message rather than hard-faulting.
8. As a maintainer, I want stricter compiler warnings (`-Wconversion -Wsign-conversion -Wshadow`) enforced on the host test suite, so that signedness or shadowing regressions are caught automatically.
9. As an instructor or peer cloning the repo, I want the Windows build script to resolve the repository path dynamically rather than referencing a hardcoded user folder, so that I can build and test locally.
10. As a student preparing for the December 28 oral defense, I want stale code comments and documentation contradictions resolved and tough instructor questions answered in the defense guide, so that my slides, docs, and live demo tell one consistent story.

## Implementation Decisions

- **Respect existing ADRs (`ADR-0001`, `ADR-0002`, `ADR-0003`):** Do not replace the cooperative SysTick RMS scheduler, `EXTI1 + TIM2->CNT` echo capture, or `EXTI10` 9600-baud software UART RX workaround.
- **No structural refactoring before submission:** Skip the architecture deepening candidates (`sensors` echo-capture extraction and `actuators` deepening) to avoid unnecessary regression risk against the already-verified Wokwi build.
- **FSM behavior (`fsm.c`):**
  - Transitioning from `STATE_BREAK_TIME` to `STATE_LOW_POWER_SLEEP` resets `timer_remaining_sec` to `default_work_duration(ctx->demo_mode)` (`25 s` demo / `25 min` normal). All other sleep transitions preserve remaining seconds.
  - Proximity wakeup uses `<= DIST_NORMAL_MAX_CM` (`<= 110 cm`), keeping `111–120 cm` as the non-waking hysteresis band.
- **UART parser & SW RX hardening (`telemetry.c`):**
  - Reject non-printable control bytes (including `'\0'`, excluding space, tab, CR, and LF) in `telemetry_uart_cmd_feed_char` by setting `parser->overflow = true`.
  - Check elapsed microsecond timeout (`dt > 12U * SW_UART_BIT_US`) before computing `(dt + (SW_UART_BIT_US / 2U)) / SW_UART_BIT_US`, flush valid trailing-high frames on timeout, and drop short mid-frame glitches (`nbits == 0U`).
  - Return `-1` from `telemetry_format_uart_status` when `snprintf` reports error or truncation (`ret < 0 || (size_t)ret >= buf_size`).
- **STM32 HAL / ISR hardening (`sketch.ino`, `config.h`):**
  - Resolve pending `TIM_SR_UIF` atomically inside `isr_echo_exti` before reading echo edge state, and set equal NVIC priority for `TIM2_IRQn` and `EXTI1_IRQn`. **Wokwi caution:** do not block waiting for `UIF` or alter `TIM2` prescaler/overflow settings; clearing `UIF` only when already set guarantees zero change in normal non-wrap ticks.
  - Check all three `HardwareTimer` pointers for `nullptr` immediately after allocation, logging `[ERR]` and halting safely if any fails.
  - Enforce `len > 0 && (size_t)len < sizeof(uart_buf)` in `Task_DisplayTelemetry`.
  - Document the `noInterrupts()`/`interrupts()` ownership invariant on `g_btnDebouncer` and `g_swUartRx`.
  - Update stale comments in `config.h` (`PA1`, `PA10`) and `sketch.ino` (`Task_SensorAcquire`: `EXTI1 + TIM2->CNT` and `12 us` trigger).
- **Host test strictness (`tests/Makefile`):** Add `-Wconversion -Wsign-conversion -Wshadow` to `CFLAGS`.
- **Portability & docs sync (`build.ps1`, `docs/*`):**
  - Derive the WSL repository path dynamically from `$PSScriptRoot` in `build.ps1`.
  - Synchronize `docs/architecture.md`, `docs/fsm_diagram.mmd`, `docs/wokwi_verification.md`, and `docs/defense_guide.md`.
- **Git workflow:** Work on a clean branch (or single local commit on `main` as instructed by the user), verify `make -C tests test` and `diagram.json`, and provide a short manual Wokwi smoke-test checklist.

## Testing Decisions

- **Host behavioral tests only:** Extend existing host test binaries under `tests/` (`test_sleep.c`, `test_pomodoro.c`) asserting external behavior:
  - `BREAK_TIME -> LOW_POWER_SLEEP` resets `timer_remaining_sec` to default work duration (both demo and normal modes), while `WORK_FOCUS -> LOW_POWER_SLEEP` still preserves remaining seconds.
  - `110 cm` wakes from sleep into paused `IDLE`, while `111 cm`, `115 cm`, and invalid readings do not.
  - Embedded `'\0'` and control bytes inside UART command lines cause the command to be rejected without leaking into the next command.
  - Trailing tab whitespace (`"DEMO\t\n"`) still parses cleanly.
  - `sw_uart_rx` safely handles timeout/overflow intervals and mid-frame short glitches without pushing garbage bytes, while still decoding `"NORMAL\n"` and trailing MSB=`1` (`0x81`).
  - `telemetry_format_uart_status` returns `-1` when given an undersized buffer.
- **Compiler checks:** Host suite must compile and pass cleanly with `-std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic`.
- **Manual simulator verification (on user's PC):** Run `.\build.ps1` and perform a 1-minute Wokwi smoke check covering: boot heartbeat, `110 cm` wakeup vs `111 cm` staying asleep, `BREAK -> SLEEP -> wake` resetting timer, and `NORMAL`/`DEMO` toggle.

## Out of Scope

- Architectural refactoring from `architecture-review.html` (candidates #1–#5).
- Adding physical hardware peripherals not emulated by Wokwi (`IWDG`, `PWR` Stop mode, `DMA`, `RTC`).
- Removing the `EXTI10` software UART RX decoder (required for Wokwi per `ADR-0003`).
- Editing `docs/proposal_email.md`, `Course outline.pdf`, or `.scratch/ergonomic-workstation-monitor/`.
