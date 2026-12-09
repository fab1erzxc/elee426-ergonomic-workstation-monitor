# Spec: Documentation truth pass before defense

Status: resolved (2026-12-09)

## Problem Statement

The documentation that ships with the project contains claims that are no longer true and that the instructor can check and disprove during the oral defense: a pin comment that still describes `TIM2_CH2` Input Capture after ADR-0002 replaced it with `EXTI1` + `TIM2->CNT`; a description of a FreeRTOS binary semaphore that never existed in the reference commit the report cites as evidence; a break-blink duty cycle that contradicts both the code and the state diagram; a host-testability claim that overstates what the host suite actually covers; and a "software low-power fully demonstrated" claim that the implementation does not support, because `__WFI()` is woken by a 1 kHz SysTick. On top of that, `AGENTS.md` points every agent at a `CONTEXT.md` domain glossary that does not exist, so the vocabulary the specs, docs and code reviews use (states, zones, timing profiles, sleep) has no single home.

The cost is not cosmetic. Each wrong claim is a question the student cannot answer on 28.12, and each missing glossary term is a naming decision re-litigated in every review.

## Solution

One documentation-only pass, finishable in 2–3 hours, that makes every checkable claim in the shipped docs true or explicitly qualified, creates the missing `CONTEXT.md` glossary, and adds a single "documented claims" table to the existing verification runbook so each number, commit hash and pin name carries the command that proves it. No firmware behaviour changes and no refactors — the pass can run before or after the module deepening work.

## User Stories

1. As a student presenter, I want every numeric claim in the defense cheat sheet to be reproducible by a command, so that I am not caught out when the instructor asks where a footprint number comes from.
2. As a student presenter, I want the echo-capture pin comment to describe the mechanism that is actually implemented, so that the source listing I show does not contradict ADR-0002.
3. As a student presenter, I want the FreeRTOS reference to be described accurately, so that `git show` on the cited commit confirms my answer instead of contradicting it.
4. As a student presenter, I want the break-blink description to match what the simulator shows, so that I am not asked which document is right.
5. As an instructor, I want the architecture report to describe the scheduling model the firmware actually uses, so that the schedulability argument is not presented as something it is not.
6. As an instructor, I want the low-power section to distinguish an architectural placeholder from demonstrated power saving, so that the report's honesty matches its rigour.
7. As an instructor, I want the test-coverage claim to name the layer it covers, so that "39 tests" is not read as "every control rule is tested".
8. As a reader, I want the quick-start section to state its real prerequisites, so that following it on a clean machine does not fail at the first command.
9. As a reader, I want the build-warning claim to be precise about what kind of warning is expected, so that a warning in the log is not read as a broken build.
10. As a future agent, I want `CONTEXT.md` to exist and define the project's vocabulary, so that specs, reviews and module names use one language.
11. As a future agent, I want the glossary to link the ADRs, so that I do not re-litigate decisions already recorded.
12. As a future agent, I want the glossary to define the terms a deepened module will be named after, so that naming happens once.
13. As a maintainer, I want a claims ledger with claim, command and expected value, so that a documentation error becomes a one-command check instead of a manual audit.
14. As a maintainer, I want the ledger to be the only place where verified numbers live, so that footprint, test count and commit references do not drift across five files.
15. As a maintainer, I want the ledger to sit in the existing verification runbook, so that no new file, script or process is introduced.
16. As a student, I want the pass to be a separate ticket from the refactors, so that documentation can be finished and frozen even if a refactor slips.
17. As a student, I want the docs to be re-checked after each refactor lands, so that deepened modules do not leave stale text behind.
18. As a course evaluator, I want the historical reference implementation to be clearly marked as historical evidence, so that it is not mistaken for the current firmware.
19. As a reader, I want the assignment document and the historical project spec left untouched, so that the record of what was originally asked stays intact.
20. As a future reviewer, I want the spec to say explicitly what this pass does not cover, so that the refactors are not smuggled into a documentation ticket.

## Implementation Decisions

**Scope.** The pass edits shipped documentation only: the README, the architecture report, the Wokwi verification runbook, the defense cheat sheet, the Mermaid state diagram, and source comments in the configuration header and the sketch. It does not edit the assignment document or the historical project spec — those are the record of what was asked and what was answered.

**Corrections (each is a claim to make true or explicitly qualify):**

1. **Echo pin comment.** The configuration header still labels the echo pin as `TIM2_CH2` Input Capture. ADR-0002 replaced hardware capture with `EXTI1` plus the `TIM2` counter. Rewrite the comment to name the implemented mechanism and point at the ADR.
2. **FreeRTOS synchronisation.** The architecture report states that the preserved reference sketch used a FreeRTOS mutex, a binary semaphore given from the button ISR, and an event queue. The cited commit contains a mutex and an event queue only; it has no ISR semaphore and no button EXTI. Rewrite the paragraph to name the two primitives that exist, and label the sketch as historical evidence rather than a current path.
3. **Schedulability.** The report presents the Liu–Layland bound as a guarantee for the implemented system. That bound is a preemptive fixed-priority result, while the firmware dispatches cooperatively in one context. Keep the utilisation arithmetic, restate what the bound does and does not prove, and name the mechanism that actually bounds latency (single dispatch pass plus a measured or assumed worst-case execution time).
4. **Host testability.** The report claims every control rule is host-testable. The host suite covers the pure modules; the application rules that live in the sketch — sleep throttling, heartbeat gating, wake-reason inference, the LCD diff cache — are outside it. Replace the blanket claim with the boundary that actually holds.
5. **Low-power.** `__WFI()` is woken by the 1 kHz SysTick, so the software sleep saves no measurable energy; it quiesces outputs and throttles acquisition. Describe it as an architectural placeholder and keep the hardware Stop-mode analysis as the physical-hardware contrast.
6. **Blink duty.** The verification runbook promises a 50/50 blink. Outputs are applied on the 200 ms control tick, so the observed duty is 600/400 ms at 1 Hz; the state diagram already says this. Make the runbook agree with the diagram.
7. **Trigger pulse.** A sketch comment says the trigger pulse is 10 µs; the code and the report use 12 µs. Align the comment with the implementation.
8. **Build warnings.** The report claims zero warnings. The build prints one library-architecture warning from the LCD library and no compiler warnings. State both, so that the log matches the claim.
9. **Quick start.** The README presents the build script as the first command without stating that it requires a WSL distribution, a cross-compiling toolchain and the Wokwi extension, and without saying that the firmware binary is a build artifact rather than a checked-in file. State the prerequisites and the artifact expectation.

**New glossary.** Create `CONTEXT.md` as the single-context glossary: system states, distance zones, timing profiles (demo and normal), modules and their responsibilities, sleep and wake vocabulary, and a short pointers section to ADR-0001, ADR-0002 and ADR-0003. The glossary is the home for any term a deepened module will be named after, so the deepening work does not invent synonyms.

**Claims ledger.** Extend the existing verification runbook with one table: claim, verification command, expected value, date verified. Seed it with the firmware footprint, the host test count, the three ADR claims (scheduler, echo capture, command reception) and the blink duty. Numbers stay in the report and the cheat sheet, but each one gains a pointer to its ledger row instead of being restated as independent truth.

**No new ADR.** This pass records no new decision; where a qualification is arguably a design decision (schedulability, low-power), add a short paragraph to the relevant existing ADR rather than creating a fourth one.

**Language.** Keep each document in the language it already uses — English for the README, architecture report, runbook and cheat sheet; Russian for the assignment document. The glossary is English, with Russian glosses only where the assignment uses a Russian term.

## Testing Decisions

**What makes a good test here.** Documentation is testable only through reproducible assertions: a command whose output is compared with a stated value. Prose cannot be tested; numbers, commit hashes, pin names, state names and file references can. A good test is one that a reader can run without reading the implementation.

**The seam.** The existing Wokwi verification runbook is the highest existing seam — one file, one checklist, one place to re-run before submission. The claims table is added there rather than in a new file or script, so the project gains no new testing seam.

**What is exercised.** No code. The verification commands are the build and test commands the project already has (host test run, firmware cross-compile), plus the repository history commands used to check the FreeRTOS claim and plain searches for the corrected claims.

**Prior art.** The runbook already walks the five acceptance criteria step by step, and the previous documentation ticket closed by recording the footprint and test count as evidence. The ledger formalises that habit.

**Acceptance.** Every ledger row passes on the day of submission; each of the nine corrections reads consistently across every file that mentions it; the glossary exists and every term used by the specs is either defined or linked.

## Out of Scope

- The module deepening candidates (Pomodoro counters, echo capture, transition events, command reception seam, lamp policy, button move) — separate tickets. This pass only obliges a ledger re-run after each lands.
- Build reproducibility fixes (portable build script, header dependencies in the test Makefile) — tooling ticket; only the README prerequisites are in scope here.
- Any firmware behaviour change, any refactor, any test change.
- The assignment document and the historical project spec: not edited.
- Translating the documentation into another language.

## Further Notes

- Deadline: defense on 2026-12-28. The pass must be completable in 2–3 hours so it can run either before or after the deepening work.
- The ledger should become the place the next architecture review checks numbers, closing the loop with the review that produced this spec.
- Verified baseline for the ledger: 39/39 host tests across six binaries; firmware 36,944 B Flash / 1,940 B RAM on the Blue Pill target; the cited reference commit exists and contains a mutex and an event queue only.

## Comments

- **2026-12-09 (executed):** All nine corrections applied. `CONTEXT.md` and `docs/roadmap.md` created; the claims ledger added to the Wokwi verification runbook. Two follow-up consistency edits: the RMS section heading in the architecture report and answer Q6 in the defense guide now carry the same preemptive-vs-cooperative qualification. Host suite re-run after the edits: 39/39. No firmware behaviour changed — the only source edits are comments in `config.h` and `sketch.ino`.
