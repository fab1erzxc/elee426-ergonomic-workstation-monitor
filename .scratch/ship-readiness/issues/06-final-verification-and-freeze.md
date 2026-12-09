# 06 — Final verification and freeze

**What to build:** The shipped tree is verified end to end and frozen. Every claims-ledger row is re-run and dated; the five acceptance criteria are walked in Wokwi with the expected serial, LCD and LED output; the host suite and the firmware build are green; the roadmap, the glossary and the architecture module table match the code, and no document contradicts another. The verified state is committed and tagged for the defense.

**Blocked by:** 02 — Pomodoro module, 03 — Echo capture module, 04 — Transition events, 05 — Sleep and alert edge behaviours.

**Status:** ready-for-agent

- [ ] Every claims-ledger row re-run and re-dated; a failing row is fixed in the document, not explained away.
- [ ] Five acceptance criteria walked in Wokwi; the observed serial, LCD and LED output recorded.
- [ ] Host suite passes in full; firmware builds with no compiler warnings; footprint recorded with the current value.
- [ ] Roadmap statuses and the architecture module table match the code; no two documents contradict each other.
- [ ] Verified state committed and tagged.
