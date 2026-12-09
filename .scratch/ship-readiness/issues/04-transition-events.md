# 04 — Transition events instead of state diffing

**What to build:** The state machine reports every transition together with its cause. The glue stops comparing state before and after each step and stops inferring the wake reason from the button event; the serial event lines and the immediate LCD refresh follow the reported transition. A proximity wake and a button wake are distinguishable in the log by construction, not by guessing.

**Blocked by:** 02 — Pomodoro module owns work and break counters.

**Status:** ready-for-agent

- [ ] Both entry points — the periodic step and the button event — return a transition event carrying from-state, to-state and cause.
- [ ] Causes distinguish at least: short press start/pause, long-hold reset, posture grace expiry, posture recovery, work → break, break → idle, away → sleep, proximity wake, button wake.
- [ ] The serial event lines and the immediate LCD refresh are sourced from the event, not from a state comparison.
- [ ] The serial format is `[EVT] FSM: FROM -> TO (CAUSE)` on a state change; `[EVT] ENTER_LOW_POWER` and `[EVT] WAKEUP: BUTTON|PROXIMITY` are retained and emitted from the same event; `[EVT] BTN:` is retained for button actions. No `X -> X` line is printed.
- [ ] A button action that leaves the state unchanged — long-hold reset already in IDLE, short press in POSTURE_WARNING — still produces an event carrying its cause, so the LCD refresh keys on the cause rather than on the button event.
- [ ] The test seams are the periodic step, the button entry point and the event formatter; the HAL glue gains no new seam.
- [ ] The wake reason is never inferred from the button event.
- [ ] Host tests assert the event and its cause, including both wake paths.
- [ ] All five acceptance scenarios behave as before; the state diagram, the runbook and the glossary are updated.
