# BloomML — aktualny stan

**CORE SIMPLIFICATION + RUNTIME UNLOCK: OPEN (2026-12-14).** [Owner decision](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md). C4 functional paused; Rule authoritative, ML Shadow. No public exposure, normal local HTTP without application admin authorization is the target; current installed baseline still contains the legacy mechanism.

| Item | Verified state |
| --- | --- |
| Product firmware source / installed | `57db3abaea6167fb95ca2a23735fd9d072f65c8b`, owner local app-only installation PASS |
| Last published Quality Gate | 16/16, frontend 321, host 78, Python 867 PASS/7 skipped, display 9 |
| Configuration and Datalogger | Actual browser draft and SD display PASS; not durable/active configuration acceptance |
| Shelly | Prior restricted single-channel ON/OFF/AUTO and same-unit second-channel evidence; open-panel product not accepted |
| RF433 | Existing software support; complete physical open-panel operation not verified |
| C4 | E2E V2 aborted during HTTP setup; V3 dispatch rejected, no execution claimed |
| CORE reduction | Baseline source inventory complete; implementation and final gate pending |

Exact receipts: [publication](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-climate-goal-enable-publication-20261214-v2.json), [actual browser draft](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-climate-actual-draft-20261214-v2.json), [E2E V2](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-climate-actual-e2e-20261214-v2.json), [source baseline](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-core-simplification-source-baseline-20261214-v2.json), [supervisor resume](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_SUPERVISOR_RESUME.md). Owner terminal installation evidence recorded in resume; not a new independent Local Agent install receipt. Last test OFF/BootLocked is historical, not a current observation. Retain local private backup/rollback.

Next: remove obsolete application access and artificial/lab restrictions; ESP-owned durable configuration; actual ordinary panel control for both supported transports; one coherent release with required gate and permitted hardware acceptance. No second engine, new loads, ML Active, repeated passed campaigns or tool-restriction bypass. If actual hardware/scope prevents an acceptance case, report it explicitly.

## 2026-12-10 — historical

Prior dated statuses, safety/qualification evidence and negative results are preserved in [the previous status document](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/CURRENT_STATUS.md) and [HISTORY.md](HISTORY.md). They are not active work orders.
