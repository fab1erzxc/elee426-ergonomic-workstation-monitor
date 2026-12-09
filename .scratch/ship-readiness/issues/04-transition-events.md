# 04 — Transition events instead of state diffing

**What to build:** The state machine reports every transition together with its cause. The glue stops comparing state before and after each step and stops inferring the wake reason from the button event; the serial event lines and the immediate LCD refresh follow the reported transition. A proximity wake and a button wake are distinguishable in the log by construction, not by guessing.

**Blocked by:** 02 — Pomodoro module owns work and break counters.

**Status:** ready-for-agent

- [ ] Both entry points — the periodic step and the button event — return a transition event carrying from-state, to-state and cause.
- [ ] Causes distinguish at least: short press start/pause, long-hold reset, posture grace expiry, posture recovery, work → break, break → idle, away → sleep, proximity wake, button wake.
- [ ] The serial event lines and the immediate LCD refresh are sourced from the event, not from a state comparison.
- [ ] The wake reason is never inferred from the button event.
- [ ] Host tests assert the event and its cause, including both wake paths.
- [ ] All five acceptance scenarios behave as before; the state diagram, the runbook and the glossary are updated.
