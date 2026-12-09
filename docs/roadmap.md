# Roadmap — ship-readiness before the 2026-12-28 defense

Working document. Items are ordered; each one starts life as its own spec or ticket under `.scratch/` (see `docs/agents/issue-tracker.md`). Documentation is a separate workstream so that it can be finished even if a refactor slips.

## Now (before defense)

1. **Docs truth pass** — spec at `.scratch/docs-truth-pass/spec.md`. Nine corrections, `CONTEXT.md`, claims ledger in the verification runbook. No behaviour change. *~2–3 h.* **Done 2026-12-09.**
2. **Pomodoro module (C1)** — one deep module owns the work and break counters. Closes the verified bug where sleeping during a break makes the break remainder the next work session. *~0.5–1 day.*
3. **Echo capture module (C2)** — the `EXTI1` + `TIM2->CNT` state machine leaves the sketch and gains a host test for the 65 ms wrap guard. *~0.5–1 day.*
4. **Build & test hygiene** — portable build script (no absolute WSL path), pinned toolchain and library versions, header dependencies in the test Makefile so a config change actually rebuilds the tests. *~2–3 h.*
5. **Transition events (C3)** — `fsm` returns `FsmEvent_t`; the sketch stops diffing state and guessing the wake reason. *~0.5 day.*
6. **Three behaviours** — silence the posture alert once the user walks away, make proximity wake match the "immediate" promise (~2 s today), fade the lamp to 0 on sleep instead of snapping. *~0.5 day.*
7. **Final verification** — re-run the claims ledger and the Wokwi end-to-end runbook, freeze the tree before the defense.

## Later (after defense, one ticket each)

- **C4 command reception seam** — hardware and software decoders as two adapters behind one interface, selected at compile time.
- **C5 lamp module** — lamp policy (inverse map, deadband, slew, sleep rule) in one module.
- **C6 button module** — move the debouncer out of the FSM header; pure relocation.
- **sensors: one entry point** — replace `update` + `update_baseline` with one call; keep the timeout sentinel private.
- **app slots** — move sleep throttling, heartbeat gating, wake-reason inference and the LCD diff cache out of the sketch.
- **SystemContext split** — 17 fields into four structs (pomodoro, posture, away, lamp).
- **Sensor-fault state** — distinguish "sensor failed" from "user is away" in the state machine and telemetry.
- **Host tests under sanitizers** and CI on push.

## Deliberately not doing

- **FreeRTOS** — ADR-0001; the emulator cannot start the kernel.
- **Input Capture** — ADR-0002; the emulator never latches `CC2IF`.
- **Dual-baud receive on `PA10`** — simulation scope; the software path is the only one Wokwi needs.
- **FSM transition table** — five states, all feature tickets closed; YAGNI before the defense.
- **Moving sources into `src/`** — no functional gain.
- **Power work on `__WFI()`** — the docs now state it is a placeholder, not a measurement.

## Standing decisions

- `PRD.md` and `.scratch/ergonomic-workstation-monitor/spec.md` are frozen records and are not edited.
- Documentation corrections are a separate spec so they can be finished independently of the refactors.
- The claims ledger lives in `docs/wokwi_verification.md`; numbers elsewhere point at it instead of restating it.
- Documentation changes do not get a new ADR; qualifications that are genuinely design decisions go into the relevant existing ADR.
