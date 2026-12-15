# BloomML — documentation map

## Start here

- [Current status](CURRENT_STATUS.md) — published source, installed firmware and device verification.
- [Product direction](PRODUCT_DIRECTION.md) and [ML contract](ML_FIRST_CONTRACT.md) — one complete product target.
- [Roadmap](PROJECT_ROADMAP.md) — integrated work and acceptance, not staged partial releases.
- [Agent instructions](../AGENTS.md) — workflow, scope, verification.

Read the relevant reference only. Distinguish the latest repository revision, the verified product implementation baseline and the last recorded installed firmware. CURRENT_STATUS records evidence; PRODUCT_DIRECTION and ML_FIRST_CONTRACT describe the intended target; PROJECT_ROADMAP describes delivery priorities. Historical notes do not supersede these documents. [Next chat](NEXT_CHAT.md) lists the references for resuming work.

## Product references

| Document | Responsibility |
| --- | --- |
| [ML_FIRST_CONTRACT](ML_FIRST_CONTRACT.md) | Joint controller, learning and acceptance |
| [ARCHITECTURE](ARCHITECTURE.md) | Stable runtime ownership and boundaries |
| [CONFIGURATION_FLOW](CONFIGURATION_FLOW.md) | Configuration transaction and state ownership |
| [NATIVE_ADMIN](NATIVE_ADMIN.md) | Operator panel and API |
| [PROJECT_LAYOUT](PROJECT_LAYOUT.md) | Source placement |
| [IO_MAP](IO_MAP.md), [DISPLAY_UI_PORT](DISPLAY_UI_PORT.md) | I/O and display contracts |
| [PSRAM_MEMORY_POLICY](PSRAM_MEMORY_POLICY.md) | Measured memory and resource policy |
| [TEST_LAB](TEST_LAB.md) | Verification, not runtime authority |
| [SANDBOX_EXECUTION_FLOW](SANDBOX_EXECUTION_FLOW.md) | Offline software workflow |

Hardware: [RF433 codes](RF433_DEVICE_CODES.md), [Shelly feedback](SHELLY_POWER_FEEDBACK.md), [serial reset](ESP32_S3_SERIAL_PORT_RESET.md), [bring-up](HARDWARE_BRINGUP_CHECKLIST.md).

Research is on demand, only for a concrete controller question: [simulator](simulator/README.md), [research lab](simulator/RESEARCH_LAB.md), [data contract](DATA_CONTRACT.md), [config matrix](CONFIG_MATRIX.md), [model pipeline](MODEL_PIPELINE.md), [ML decision report](ML_DECISION_REPORT.md). Do not mix v4/v5 tooling schemas with production climate-v6 (44 features / 6 outputs).

History: [HISTORY](HISTORY.md), [CHANGELOG](CHANGELOG.md), [audit archive](AUDIT_STATUS.md), [archived checkpoints](https://github.com/MichalMatu/bloomml/tree/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints). Retain exact source and evidence links, not copied reports. The current tree keeps the [December 10 UX checkpoint](checkpoints/2026-12-10-ux-autonomous-work.md) referenced by research tooling. Retired [stabilization](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/STABILIZATION_HANDOFF.md), [performance](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/PERFORMANCE_HANDOFF.md) and [P1](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/P1_BACKEND_INTEGRATION.md) handoffs remain historical evidence.

## Verification

- `make check-docs` and `make doctor`: live links/commands and read-only environment diagnostics.
- `make check-fast`, `make check-scoped SCOPE=docs`: focused development checks; select actual affected scopes.
- `make check-push`: required full exact-source publication gate. No skip-based publication or substitution by unrelated PASS/cache hits.
- `make repo-metrics`: read-only source baseline, not inferred test coverage.

The full gate records source SHA, worktree fingerprint, observed tool versions, stage results, counts where available and checksummed logs in `build/quality-*/report.json`. Hardware, actual physical observation and model quality require separate evidence. Keep reports/unique evidence and rollback, reuse disposable caches. For task recovery follow [AGENTS.md](../AGENTS.md), including exact binding, immutable task IDs and terminal results; preserve work on mismatch. The existing `scripts/task_scope_guard.py` checks scoped worktree receipts where applicable. Python 3.11 is the reproducible host contract; record actual version, do not infer coverage or resource margins.

See [prior documentation map](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/README.md) for detailed historical Q1 and recovery notes.
