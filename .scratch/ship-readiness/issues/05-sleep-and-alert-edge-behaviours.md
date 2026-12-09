# 05 — Sleep and alert edge behaviours

**What to build:** Three end-to-end behaviours the project promises and the firmware does not deliver.

- Walking away during a posture warning silences the alert within one control tick — red LED off, buzzer off — while the away timer keeps running, so an empty desk is not beeping for the whole away timeout.
- Returning to the normal zone wakes the system within about one sensor poll plus one control tick, even when the distance filter was full of timeouts before sleep; today it takes two samples at the sleep polling rate.
- Entering sleep ramps the lamp to zero with the existing slew step instead of snapping, and the lamp is at zero for every later tick of the sleep state.

**Blocked by:** 04 — Transition events instead of state diffing.

**Status:** ready-for-agent

- [ ] Away zone during POSTURE_WARNING: red LED and buzzer turn off on the next control tick; the away timer still runs and sleep still happens after the away timeout.
- [ ] A return to the normal zone wakes within one sensor poll plus one control tick, including after a timeout streak.
- [ ] Sleep entry ramps the lamp; it reaches 0% within 4 s and stays there.
- [ ] Host tests cover all three behaviours; the existing suite stays green.
- [ ] The state diagram, the runbook and the claims ledger agree with the observed behaviour.
