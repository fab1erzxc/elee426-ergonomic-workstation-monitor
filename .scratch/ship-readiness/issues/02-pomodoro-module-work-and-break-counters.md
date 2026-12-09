# 02 — Pomodoro module owns work and break counters

**What to build:** Work and break become two phases of one module that owns their remaining time, so the wrong-counter bug cannot be expressed: today, sleeping during a break leaves the break remainder in the counter, and the next work session inherits it. In the Normal profile, walking away during a break, waking into IDLE and pressing the button starts a full work session — not the leftover break. A runtime profile switch yields a duration that belongs to the selected profile by a documented rule, and the switch is visible in telemetry instead of silently shortening a session.

**Blocked by:** 01 — Build and test hygiene.

**Status:** ready-for-agent

- [ ] Normal profile: leave during a break, wake into IDLE, short press → WORK_FOCUS with the full work duration.
- [ ] A profile switch during an active work or break phase yields a duration belonging to the selected profile by an explicitly documented rule (reload, clamp, or defer to the next session boundary), and the transition is visible in telemetry.
- [ ] The FSM no longer stores or manipulates the phase counters itself; start, pause, reset, tick and profile switch cross the module interface.
- [ ] Host tests cover: break → sleep → wake → start; profile switch in IDLE, WORK_FOCUS and BREAK_TIME; countdown drift across a long tick; every existing test still passes.
- [ ] The architecture module table, the glossary and the roadmap reflect the new module.
