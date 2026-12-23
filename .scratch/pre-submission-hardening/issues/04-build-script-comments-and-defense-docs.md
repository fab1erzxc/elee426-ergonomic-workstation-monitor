# 04: Make build.ps1 portable and synchronize submission & defense docs

**What to build:** Remove the hardcoded local username path from `build.ps1`, synchronize submission documentation and the UML state diagram with the hardened firmware behavior, and expand the oral-defense guide with crisp answers to the toughest instructor questions identified during the adversarial audit.

**Blocked by:** 01: Fix FSM break-to-sleep timer reset and 110 cm wakeup boundary, 03: Harden STM32 echo ISR, timer allocation, and stale firmware comments

**Status:** ready-for-agent

## Allowed Scope
- Modify **only**: `build.ps1`, `docs/fsm_diagram.mmd`, `docs/architecture.md`, `docs/wokwi_verification.md`, `docs/defense_guide.md`.
- Do **not** touch `docs/proposal_email.md`, `Course outline.pdf`, `README.md` (unless a test count needs updating — update `39` only to the new exact passing count!), or `.scratch/ergonomic-workstation-monitor/`.

## Detailed Instructions
1. **`build.ps1`:** Replace hardcoded `/mnt/c/Users/Makar1/PROG/embedded_sys_wokwi` with a path derived dynamically from `$PSScriptRoot` (converting `C:\...` -> `/mnt/c/...` in PowerShell or via `wslpath -u "$PSScriptRoot"`). Keep the exact same two steps (`make -C tests test` and `./scripts/build_stm32.sh`).
2. **`docs/fsm_diagram.mmd`:**
   - Update `STATE_BREAK_TIME --> STATE_LOW_POWER_SLEEP` label to note that `TMR` resets to default work duration (`25 s` / `25 min`).
   - Update `STATE_LOW_POWER_SLEEP --> STATE_IDLE` proximity condition from `dist < 110 cm` to `dist <= 110 cm`.
3. **`docs/architecture.md`:**
   - Fix `sprintf` -> `snprintf` in the HW/SW partitioning table (`telemetry.c`).
   - Clarify `<= 110 cm` wakes from sleep (`111–120 cm` stays asleep).
   - Note that on the very first ultrasonic sample (`count == 1`), a single timeout yields `distance_valid = false`.
   - Clarify on `R_3` that the fixed-point formula matches cooperative non-preemptive execution (`C_1 + C_2 + C_3 = 22 ms`) only because `22 <= 100`.
   - Add a short real-silicon hardware note that HC-SR04 `5V ECHO` requires a `1 kΩ / 2 kΩ` voltage divider before non-5V-tolerant `PA1` on a physical Blue Pill.
   - Update the unit test count in Section 8 to match the actual `make -C tests test` output after tickets `01`–`02`.
4. **`docs/wokwi_verification.md`:**
   - Clarify that the very first UART line at boot shows `DIST=0,PWM=5` (before the first echo completes and while lamp slew ramps from `0%`), settling quickly to `DIST=70,PWM=24`.
   - Update wakeup boundary text from `< 110 cm` to `<= 110 cm`, and note `BREAK_TIME -> SLEEP` resets `TMR` to work duration.
   - Update the unit test count to match actual passing tests.
5. **`docs/defense_guide.md`:**
   - Update the first-boot / `<= 110 cm` / test-count notes to match the docs above.
   - Add 5 tough oral-defense Q&As (concise EN answers + matching RU bullets in Section 4):
     1. Cooperative `I2C1` hang risk & missing `IWDG`.
     2. Target vs measured WCET (`5/2/15 ms`) & cooperative vs preemptive `R_3` formula.
     3. `BREAK_TIME -> LOW_POWER_SLEEP` timer reset behavior (and why it was fixed).
     4. Real-silicon Blue Pill gotchas (`PA1` 5V divider, `PA10` 9600 vs 115200, `__WFI()` waking 1000×/s on `SysTick` vs Stop mode).
     5. `EXTI10` real-silicon noise caveat (`#ifdef WOKWI_SIM` / HW `USART1 RX` on real board) & `<= 500 ms` `sw_uart_rx_flush` latency.

## Acceptance Criteria
- [ ] `build.ps1` contains no hardcoded personal paths (`Makar1`).
- [ ] All docs agree on: `<= 110 cm` wakeup, `BREAK_TIME -> SLEEP` timer reset, first-boot `DIST=0,PWM=5`, `snprintf`, exact passing test count, and real-silicon `PA1` divider caveat.
- [ ] `docs/proposal_email.md`, `Course outline.pdf`, and `.scratch/ergonomic-workstation-monitor/` remain untouched.
- [ ] `make -C tests test` passes and `python3 -m json.tool diagram.json > /dev/null` succeeds.
