# BloomML Test Lab — verification scope

Current work order: [CURRENT_STATUS.md](CURRENT_STATUS.md), [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md). Test Lab is verification, not a runtime owner or an access policy.

## Active test inventory

- Configuration and execution: actual ordinary local ESP browser Add/Edit/Delete/Save, both supported socket transports OFF/AUTO/ON, reload/another client/reboot persistence, Input/Targets/Processing observer and full retained SD history/export. Historic access/lab tests describe prior implementation; retain genuine validation, timing, faults, identity, persistence, execution ownership and Safety evidence.
- Physical evidence: only applicable admitted execution and identified designated unloaded devices; finish OFF. Shelly command acceptance and actual relay readback differ; RF TX is not physical relay confirmation. A host/build/mock PASS is not hardware qualification. No unapproved loaded experiment or ML authority change.
- Integrated climate/model: all supported temperature, humidity, CO2 and optional scheduled light interactions, conflicting goals and automatic compromise, energy/switching, partial/full inventory, actual consumed inputs, trustworthy execution and same-cycle SD, learning/persistence/recovery, Rule fallback and independent Safety. Targeted real/calibrated trajectories and independent holdout only as needed. ML primary only after qualified evidence. Verify full archive/export, diagnostics truth, resource margins and failure behavior. Tests are internal verification, not separate incomplete product releases. See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md).
- Reuse existing suites and retained evidence: M03–M06, C1/C2 neutral compiler and P1 integration, thermal/freshness/fault/lifecycle/journal, existing SD/clock/network/display and model parity checks. Do not repeat passed campaigns unless affected. See [P1 evidence](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/P1_BACKEND_INTEGRATION.md).

## Reproducible Test Lab commands

Existing Makefile/CMake/pytest are registration authorities. Use existing toolchains and isolated build caches. `make test-lab-index` derives the catalog. `make test-lab` covers virtual HIL, lifecycle/fault/IPO, recovery and replay; `make test-lab-stage13` covers optional actual-model parity; `make test-lab-native-admin` is the current native software suite, to be reconciled with removal of obsolete access code. Use `PYTHON=.venv/bin/python` and existing configured cJSON/toolchain inputs where needed. Existing exact CTest registration and nonempty-collection checks remain; update registrations alongside actual deletion, no new framework.

Run focused changed-path QA and mandatory normal full publication gate once on exact final source; verify actual installed image and real panel separately when applicable. Retain the report, exact SHA, scoped receipt and failure evidence, not copied full logs. See [documentation map](README.md) for quality entrypoints. Separate host/simulator, compilation, physical observations and model decision quality. No fabricated time alignment, readback or pass.

## 2026-12-10 — retained historical evidence

Previous TL01–TL08, BLE, clock, SD, native HTTP, H0–H3, thermal and recovery records, original toolchain command variants and their exact scoped results remain in [the previous Test Lab document](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/TEST_LAB.md) and Git. They are evidence, not an instruction to keep old product locks or restart completed work.
