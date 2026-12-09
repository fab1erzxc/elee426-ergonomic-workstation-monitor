# 03 — Echo capture as a testable module

**What to build:** The ultrasonic acquisition logic — arm, rising edge, falling edge, the guard for a pulse longer than one 16-bit counter wrap, and the abort for an echo that never falls — becomes a module driven by explicit calls instead of living inside interrupt handlers. The wrap guard, the double-wrap abort, a re-arm before the previous pulse completes, and a stale pulse from the previous cycle each get a host test. Distance behaviour in the simulator is unchanged.

**Blocked by:** 01 — Build and test hygiene.

**Status:** ready-for-agent

- [ ] Acquisition logic lives in one module; the interrupt handlers only forward the pin level and the timer count and call into it.
- [ ] A pulse longer than one 16-bit wrap is rejected; a valid pulse that wraps once is measured correctly.
- [ ] An echo that never falls aborts and cannot spoof the next measurement.
- [ ] Re-arming before the previous pulse completes does not produce a stale reading.
- [ ] Host tests cover: normal pulse, single wrap, double-wrap abort, re-arm mid-pulse, stale pulse.
- [ ] In the simulator, median-3 still rejects single spikes and isolated timeouts; ADR-0002 remains an accurate account of the mechanism.
- [ ] The architecture module table names the new module and the roadmap status is updated.
