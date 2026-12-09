# 01 — Build and test hygiene

**What to build:** A clean checkout at any path can be verified with one command. Editing a threshold in the configuration or a module header recompiles the affected host tests instead of silently reusing stale binaries; the build script derives its own location instead of a machine-specific path; the toolchain, core and LCD library versions are pinned. A reader on another machine can clone, build and see `39/39` without guessing prerequisites.

**Blocked by:** None — can start immediately.

**Status:** ready-for-agent

- [ ] Editing a configuration or module header and re-running the host suite recompiles the affected binaries — proved by a dry run, not by reading the rules.
- [ ] The build script works from a checkout at a different absolute path and embeds no user directory; the WSL distribution is a documented parameter, not a hardcoded assumption.
- [ ] Toolchain, core and LCD library versions are pinned in the repository and stated in the quick start.
- [ ] One command still runs the full host suite and produces the firmware from a clean checkout.
- [ ] The claims-ledger rows for the host suite and the firmware footprint are re-verified and re-dated.
- [ ] The quick-start prerequisites match what the script actually needs, and the README says that the firmware binary is a build artifact.
