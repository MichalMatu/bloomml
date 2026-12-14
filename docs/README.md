# BloomML — documentation map

**Current resume:** see [CURRENT_STATUS.md](CURRENT_STATUS.md) and [NEXT_CHAT.md](NEXT_CHAT.md); historical checkpoints do not reopen passed work. Direct Shelly Gen4 RAM MVP is accepted in the recorded single-channel and same-unit dual-channel scope. Latest firmware candidate is published/built offline, not installed. Distinct-device outage and persistence remain unqualified; Rule authoritative, ML Shadow. [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) is normative.

Current product docs are authoritative; dated checkpoints preserve implementation evidence. The latest [repository repair checkpoint](checkpoints/2026-11-07-bloomml-general-repository-repair.md) records exact-source web/panel gates and the physical gate still blocked. Historical plans do not reopen closed work.

## Read first

For normal product work read, in order:

1. `../AGENTS.md` — repository/work-mode and safety rules.
2. `ML_FIRST_CONTRACT.md` (target) and `CURRENT_STATUS.md` (actual state) — what is finished, what is active, and what must not be reopened without new evidence.
3. `CONFIGURATION_FLOW.md` — one canonical sensor/parameter/control/output matrix and DeviceProfile v2 draft/driver graph state.
4. `PRODUCT_DIRECTION.md` — what the operator product is and which panels are only research/developer tools.
5. `ARCHITECTURE.md` — ownership and runtime boundaries.
6. `PROJECT_ROADMAP.md` — current order of work.
7. The subsystem document for the change. Current commissioning uses `NATIVE_ADMIN.md`; verification uses `TEST_LAB.md`.

`PROJECT_LAYOUT.md` is the repository map. `IO_MAP.md` is the compact I/O/runtime map.

## Current product documents

| Document | Role |
| --- | --- |
| `ML_FIRST_CONTRACT.md` | canonical target, installation adaptation, subset coverage, Kaggle and acceptance gates |
| `CURRENT_STATUS.md` | current implemented/tested/blocked truth and next hardware action |
| `CONFIGURATION_FLOW.md` | canonical current IPO contract, runtime owners and activation gate (not phase history) |
| `PRODUCT_DIRECTION.md` | canonical product UX/contract direction and ML qualification gates |
| `AUDIT_STATUS.md` | scoped audit results, evidence limits and open full-audit gates |
| `checkpoints/2026-11-07-bloomml-general-repository-repair.md` | new source audit, repairs, test evidence and next-chat boundary |
| `NEXT_CHAT.md` | current continuation point, verified evidence, deferred work and scope gates |
| `checkpoints/2026-11-07-bloomml-documentation-freeze-handoff.md` | final consolidated checkpoint and restart dependency |
| `checkpoints/2026-11-07-bloomml-ipo-v2-hardware-qualification-gate.md` | new CrowPanel build and NVS adapter fault-matrix evidence; authorized device absent |
| `checkpoints/2026-11-07-bloomml-ipo-v2-activation-transaction.md` | qualified host-only transaction owner, explicit closed hardware gate and remaining device gates |
| `checkpoints/2026-11-07-bloomml-ipo-quality-gate-b5.md` | prior B5 change record, now host-qualified at the later transaction checkpoint |
| `ARCHITECTURE.md` | stable ownership/safety architecture |
| `PROJECT_ROADMAP.md` | ordered product priorities |
| `NATIVE_ADMIN.md` | current local HTTP panel and admission boundaries; historical HTTPS engineering evidence |
| `TEST_LAB.md` | scoped lab entrypoints, replay, ML and hardware evidence |
| `DISPLAY_UI_PORT.md` | Clay/menu/button/simulator contract |
| `PROJECT_LAYOUT.md` | repository structure and where new code belongs |
| `IO_MAP.md` | compact production I/O and truth boundaries |
| `SANDBOX_EXECUTION_FLOW.md` | repository-only execution workflow |

## Hardware/operations references

These are current reference documents, not active roadmaps:

- `RF433_DEVICE_CODES.md`
- `SHELLY_POWER_FEEDBACK.md`
- `ESP32_S3_SERIAL_PORT_RESET.md`
- `HARDWARE_BRINGUP_CHECKLIST.md`

Hardware evidence belongs to exact executable SHAs. A software build or simulator result is never physical qualification.

## Research and legacy-contract documentation

The repository contains two different ML/data-contract generations. Do not mix them:

- production controller: `schemas/environment-controller.v6.json`, 44 climate features / 6 climate outputs, Rule-authoritative runtime;
- older broad growbox simulator/tooling contract: `schemas/environment-controller.json` (v4), 128 features / 15 outputs including pots.

The following documents primarily describe the research/tooling side and are not production runtime contracts:

- `DATA_CONTRACT.md`
- `CONFIG_MATRIX.md` / `CONFIG_MATRIX.csv`
- `MODEL_PIPELINE.md`
- `ML_DECISION_REPORT.md` / `.json`
- `simulator/*`

They remain because tools and research workflows still use them. They must not be used to infer current firmware ownership, active output authority or the current product roadmap.

## Integrated research tooling (separate from production authority)

The former research branch content is now present on `main`; the research work remains logically isolated, not production-qualified. Historical MPC research entry point (not active work order): [research status](simulator/RESEARCH_STATUS.md), [MPC roadmap](simulator/MPC_ROADMAP.md), [Kaggle execution](simulator/KAGGLE_EXECUTION.md), [archived 2026-11-04 checkpoint](checkpoints/2026-11-04-bloomml-mpc-resume-complete.md). Historical branch names inside dated checkpoints are provenance only.

## History

- `HISTORY.md` — compact milestone/evidence index.
- `CHANGELOG.md` — concise change history.

Detailed retired handoffs, phase plans and superseded audits stay in Git history instead of live docs.

## Documentation rules

- `CURRENT_STATUS.md` must describe the current phase, not a completed blocker.
- `PROJECT_ROADMAP.md` must not reopen work already marked closed in `CURRENT_STATUS.md`.
- architecture docs describe stable contracts; exact transient CI/task identities belong in status/history.
- research docs must say which contract generation they describe.
- vendor/reference code is never automatically production code.
- when a subsystem gets a dedicated live document, keep implementation detail there instead of duplicating it across README/status/roadmap.

## Local quality entrypoints

Run `make check-docs` for the live documentation checks and `make doctor` for read-only local environment diagnostics. The latter reports mismatches without installing tools or contacting hardware. Sandbox-specific requirements remain in SANDBOX_EXECUTION_FLOW.md; a different local tool version is not evidence that the sandbox pack contract has changed.

### Verification levels

- FAST: `make check-fast` — existing formatting/lint/schema hooks, architecture and live documentation. Run focused tests for the changed module.
- SCOPED: `make check-scoped SCOPE=docs` (or tooling, backend, frontend, firmware, lab). Research accepts explicit test paths via the scoped script. Shared contracts require every affected scope; a scoped PASS never authorizes publication.
- FULL / PUBLICATION: `make check` or the installed pre-push gate (`make check-push`); required checks include frontend, architecture, docs, non-hardware Python, host/display C++, clang-tidy and firmware builds. No skip-based publication. Run focused checks during development and let the normal publication hook perform the required full gate once against the exact publishable source. No reuse of an unrelated PASS or compiler-cache hit. Do not run full gates on a mixed unpublished UX/Q1 tree and call them exact publication evidence.

### Publication evidence

The existing publication gate emits a unique local `build/quality-*/report.json` with source SHA and worktree fingerprint, observed tool versions, stage results, elapsed times, test counts where machine-readable, and checksummed logs. CTest counts are registered executables, not inner assertions; Stage28D standalone executables report executed suites only. Missing required stages or zero executed tests cannot yield PASS. Hardware/ML qualification and production admission are not inferred. A dirty-tree report is not an exact-source publication receipt; retain the exact publishable source and gate report separately from disposable build caches.

### Lightweight metrics and task recovery

`make repo-metrics` records a source-fingerprinted, read-only baseline of owned source counts and largest files, available coverage tooling, existing static/cycle checks and unmeasured resource classes. It does not execute tests, install packages, read board telemetry, or infer coverage from test counts. Coverage is optional until a scoped measurement is justified; report Python/C++/frontend separately with exact source and selected suites. Use existing Ruff, architecture, frontend module boundaries and clang-tidy instead of new competing analyzers. Dead-code/dependency removals require demonstrated unused paths, not file size. Firmware flash and static memory can use exact-build ELF/map and SDK size output; runtime internal heap, PSRAM, stack watermarks and latency remain hardware evidence under PSRAM_MEMORY_POLICY.md. No speculative memory changes.

Before resuming a task, inspect fresh GitHub main and daemon identity, terminal result of the last immutable task, expected binding/branch and approved scope. For Q1's managed worktree, `scripts/task_scope_guard.py` verifies a baseline and previous scope receipt with their externally recorded SHA-256 hashes, local HEAD/origin/main, unstaged path set and every protected/scoped file hash. It never cleans, resets or stashes. A mismatch stops the affected task; preserve other work. Reuse an existing successful focused receipt only for the same source, inputs, scope, configuration and toolchain. A receipt, cache hit or dirty-tree result cannot replace the normal full publication gate on the exact candidate. Keep the final receipt and handoff separate from disposable caches. Do not start another task while the daemon is active; use a new task ID for repair, not mutable task payloads.

Q1 local diagnostic caveat: Python 3.13.9 was observed in the existing Local Agent environment, while the declared reproducible Python contract remains 3.11. The exact publication report records the actual version; do not claim a 3.11 reproduction from this run. Coverage providers were not installed/measured; no new dependency or hardware work is implied. C3 canonical recovery archive is already retained in Git and its published bytes were verified.
