# 05 — Sleep and alert edge behaviours

**What to build:** Three end-to-end behaviours the project promises and the firmware does not deliver.

- Walking away during a posture warning silences the alert within one control tick — red LED off, buzzer off — while the away timer keeps running, so an empty desk is not beeping for the whole away timeout.
- Returning to the normal zone wakes the system within about one sensor poll plus one control tick, even when the distance filter was full of timeouts before sleep; today it takes two samples at the sleep polling rate.
- Entering sleep ramps the lamp to zero with the existing slew step instead of snapping, and the lamp is at zero for every later tick of the sleep state.

**Blocked by:** 04 — Transition events instead of state diffing.

**Status:** resolved (2026-12-10)

- [x] Away zone during POSTURE_WARNING: red LED and buzzer turn off on the next control tick; the away timer still runs and sleep still happens after the away timeout.
- [x] A return to the normal zone wakes within one sensor poll plus one control tick, including after a timeout streak.
- [x] Sleep entry ramps the lamp; it reaches 0% within 4 s and stays there.
- [x] Host tests cover all three behaviours; the existing suite stays green.
- [x] The state diagram, the runbook and the glossary are updated and agree with the observed behaviour (live Wokwi verification in ticket 06).

## Comments

- **2026-12-10 (Agent):**
  - Updated `fsm.c` (`clear_indicators`, `fsm_step`) so entering `ZONE_AWAY` during `STATE_POSTURE_WARNING` silences red LED and buzzer immediately on the next control tick while keeping `away_active` running toward `STATE_LOW_POWER_SLEEP` (and resumes alerting if the user leans back `< 45 cm` before away timeout expires).
  - Added `sensors_update_sleep()` in `sensors.h` / `sensors.c` and wired `Task_SensorAcquire` (`sketch.ino`) to call it during `STATE_LOW_POWER_SLEEP`, resetting the median-3 window so a valid return wakes within one sleep sensor poll plus one control tick after both timeout and away streaks without weakening awake-mode median-3 glitch rejection.
  - Updated `apply_sleep_outputs()` and `update_adaptive_lamp()` in `fsm.c` so sleep entry slews `lamp_pwm_pct` down toward `0%` by `LAMP_SLEW_STEP_PCT` (`5%/200 ms`, reaching `0%` within `4 s` from `100%`) and holds `0%` on every subsequent sleep tick.
  - Added host tests in `tests/test_sleep.c` (`test_fsm_away_during_posture_warning_silences_alert_and_sleeps`, `test_sensors_and_fsm_wake_on_first_valid_poll_after_timeout_streak`, `test_fsm_sleep_entry_ramps_lamp_to_zero_within_4s_and_stays_zero`) and updated prior sleep-entry snap assertions in `tests/test_sleep.c` and `tests/test_lighting.c`.
  - Updated `docs/fsm_diagram.mmd`, `docs/wokwi_verification.md` (including claims ledger rows), `docs/architecture.md`, `docs/roadmap.md`, `docs/defense_guide.md`, and `README.md`.
  - Verified `52/52` host tests (`test_baseline` 5, `test_scheduler` 7, `test_posture` 13, `test_lighting` 7, `test_pomodoro` 11, `test_sleep` 9) and STM32 build (`37836` B Flash / `57%`, `1952` B RAM / `9%`). (Live Wokwi end-to-end check remains part of ticket 06.)
