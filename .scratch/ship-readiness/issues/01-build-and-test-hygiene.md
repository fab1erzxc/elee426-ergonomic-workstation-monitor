# 01 — Build and test hygiene

**What to build:** A clean checkout at any path can be verified with one command. Editing a threshold in the configuration or a module header recompiles the affected host tests instead of silently reusing stale binaries; the build script derives its own location instead of a machine-specific path; the toolchain, core and LCD library versions are pinned. A reader on another machine can clone, build and see `39/39` without guessing prerequisites.

**Blocked by:** None — can start immediately.

**Status:** resolved (2026-12-09)

- [x] Editing a configuration or module header and re-running the host suite recompiles the affected binaries — proved by a dry run, not by reading the rules.
- [x] The build script works from a checkout at a different absolute path and embeds no user directory; the WSL distribution is a documented parameter, not a hardcoded assumption.
- [x] Toolchain, core and LCD library versions are pinned in the repository and stated in the quick start.
- [x] One command still runs the full host suite and produces the firmware from a clean checkout.
- [x] The claims-ledger rows for the host suite and the firmware footprint are re-verified and re-dated.
- [x] The quick-start prerequisites match what the script actually needs, and the README says that the firmware binary is a build artifact.

## Comments

- **2026-12-09 (Agent):**
  - Updated `tests/Makefile` to compile `.o` targets with `-MMD -MP` (`DEPFLAGS`) and `.SECONDARY:` + `-include $(wildcard $(BUILD_DIR)/*.d)`, so edits to `config.h`, `types.h`, module headers, or `tests/test_runner.h` rebuild only affected objects and binaries. Verified with `make -C tests -n test`: no-op run executes zero compiles; `touch actuators.h` recompiles only `actuators.o`, `fsm.o`, and dependent test binaries (`test_scheduler` untouched); `touch config.h` recompiles all dependent objects.
  - Updated `build.ps1` to derive the checkout root via `$PSScriptRoot` + `WSLENV=REPO_ROOT/p` (no hardcoded user/repo paths, handles spaces, checks `$LASTEXITCODE`) and accept `-WslDistro` (or `$env:WSL_DISTRO`, default `Ubuntu`).
  - Pinned `arduino-cli` (`1.6.0` checked in `scripts/build_stm32.sh`), `STMicroelectronics:stm32` (`3.1.0` in `sketch.yaml`), and `LiquidCrystal I2C` (`1.1.2` in `sketch.yaml` and `libraries.txt`). Set `scripts/build_stm32.sh` executable (`100755`) with LF endings.
  - Updated `README.md` Quick Start and `docs/wokwi_verification.md` prerequisites/ledger. Verified `.\build.ps1 -WslDistro Ubuntu` from a separate clean directory with spaces (`%TEMP%\ewm clean checkout`) and from the repo root: `39/39` host tests pass, `36944` B Flash (56%) / `1940` B RAM (9%), `build/sketch.ino.bin` and `.elf` generated.
