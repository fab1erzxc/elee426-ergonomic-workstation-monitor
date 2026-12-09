# 03 — Echo capture as a testable module

**What to build:** The ultrasonic acquisition logic — arm, rising edge, falling edge, the guard for a pulse longer than one 16-bit counter wrap, and the abort for an echo that never falls — becomes a module driven by explicit calls instead of living inside interrupt handlers. The wrap guard, the double-wrap abort, a re-arm before the previous pulse completes, and a stale pulse from the previous cycle each get a host test. Distance behaviour in the simulator is unchanged.

**Blocked by:** 01 — Build and test hygiene.

**Status:** ready-for-human

- [x] Acquisition logic lives in one module; the interrupt handlers only forward the pin level and the timer count and call into it.
- [x] A pulse longer than one 16-bit wrap is rejected; a valid pulse that wraps once is measured correctly.
- [x] An echo that never falls aborts and cannot spoof the next measurement.
- [x] Re-arming before the previous pulse completes does not produce a stale reading.
- [x] Host tests cover: normal pulse, single wrap, double-wrap abort, re-arm mid-pulse, stale pulse.
- [ ] In the simulator, median-3 still rejects single spikes and isolated timeouts; ADR-0002 remains an accurate account of the mechanism.
- [x] The architecture module table names the new module and the roadmap status is updated.

## Comments

- **2026-12-09 (Agent):**
  - Extracted the ultrasonic `EXTI1` + `TIM2->CNT` acquisition state machine into `echo_capture.h` / `echo_capture.c` (`EchoCapture_t`, `EchoCaptureState_t`, `echo_capture_init`, `echo_capture_arm`, `echo_capture_edge`, `echo_capture_overflow`, `echo_capture_take`).
  - Updated `sketch.ino` so `isr_echo_exti`, `isr_echo_overflow`, `hal_trigger_ultrasonic`, and `Task_SensorAcquire` delegate directly to `echo_capture_*` under `noInterrupts()`/`interrupts()`.
  - Added host tests in `tests/test_posture.c` (`test_echo_capture_normal_pulse_and_single_wrap`, `test_echo_capture_double_wrap_abort_rearm_and_stale`) covering normal pulse, single wrap, >1 wrap rejection, double-wrap abort, mid-pulse re-arm, and stale read/unread pulse protection.
  - Updated `CONTEXT.md`, `README.md`, `docs/architecture.md`, `docs/roadmap.md`, `docs/wokwi_verification.md`, and `docs/defense_guide.md`; ADR-0002 remains accurate.
  - Verified `44/44` host tests (`test_posture` 12) and STM32 firmware build (`37324` B Flash / `56%`, `1952` B RAM / `9%`). (Live Wokwi median-3 simulator run remains part of ticket 06 end-to-end verification.)
