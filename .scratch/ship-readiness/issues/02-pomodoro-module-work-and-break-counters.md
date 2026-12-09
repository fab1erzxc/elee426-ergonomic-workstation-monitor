# 02 — Pomodoro module owns work and break counters

**What to build:** Work and break become two phases of one module that owns their remaining time, so the wrong-counter bug cannot be expressed: today, sleeping during a break leaves the break remainder in the counter, and the next work session inherits it. In the Normal profile, walking away during a break, waking into IDLE and pressing the button starts a full work session — not the leftover break. A runtime profile switch yields a duration that belongs to the selected profile by a documented rule, and the switch is visible in telemetry instead of silently shortening a session.

**Blocked by:** 01 — Build and test hygiene.

**Status:** resolved (2026-12-09)

- [x] Normal profile: leave during a break, wake into IDLE, short press → WORK_FOCUS with the full work duration.
- [x] A profile switch during an active work or break phase yields a duration belonging to the selected profile by an explicitly documented rule (reload, clamp, or defer to the next session boundary), and the transition is visible in telemetry.
- [x] The FSM no longer stores or manipulates the phase counters itself; start, pause, reset, tick and profile switch cross the module interface.
- [x] Host tests cover: break → sleep → wake → start; profile switch in IDLE, WORK_FOCUS and BREAK_TIME; countdown drift across a long tick; every existing test still passes.
- [x] The architecture module table, the glossary and the roadmap reflect the new module.

## Comments

- **2026-12-09 (Agent):**
  - Added `pomodoro.h` / `pomodoro.c` (`Pomodoro_t`, `PomodoroPhase_t`, `PomodoroEvent_t`) owning separate `work_remaining_sec` and `break_remaining_sec` counters, drift-free sub-second tick accumulator, and runtime profile **reload** rule (`pomodoro_set_demo_mode` reloads active/paused counters to the selected profile's full duration on profile change).
  - Removed raw counter fields (`timer_remaining_sec`, `timer_tick_init`, `timer_last_tick_ms`) and duplicate `demo_mode` from `SystemContext_t` (`types.h`), delegating start/pause/cancel-break/reset/tick/profile-switch in `fsm.c` across the `pomodoro` API.
  - Added `telemetry_format_mode_event` (`[EVT] MODE=<DEMO|NORMAL>,TMR=<sec>`) in `telemetry.c/.h` and wired `sketch.ino` to emit it on runtime profile changes.
  - Updated `CONTEXT.md`, `README.md`, `docs/architecture.md`, `docs/roadmap.md`, `docs/wokwi_verification.md`, and `docs/defense_guide.md`.
  - Verified `42/42` host tests (`test_baseline` 4, `test_scheduler` 7, `test_posture` 10, `test_lighting` 7, `test_pomodoro` 9, `test_sleep` 5) and STM32 build (`37308` B Flash / `56%`, `1952` B RAM / `9%`).
