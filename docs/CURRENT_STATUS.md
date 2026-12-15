# BloomML — current status

2026-12-14: integrated target confirmed; earlier CORE/C4 execution blockers remain HOLD. [Current owner scope](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md). Rule authoritative, ML Shadow. Owner confirmed the complete coupled system, automatic compromises/energy/switching, full retained SD history/export and one integrated implementation. See [ML contract](ML_FIRST_CONTRACT.md); this is not a claim of implementation. [Product direction](PRODUCT_DIRECTION.md) describes the target, not deployed behavior.

| Item | Verified state |
| --- | --- |
| Latest previously verified product-code checkpoint | `9075656ee5c6a508965c282288160b73faa4688f`, exact full Quality Gate PASS ([receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-history-existing-climate-output-projections-20261214-v2.json)) |
| Last known installed source | `57db3abaea6167fb95ca2a23735fd9d072f65c8b`, owner installation evidence; not freshly verified on hardware |
| Independent cleanup | Published `cd6ffbf`, full gate PASS, frontend 322/322 on that candidate |
| Shelly observation expiry fix | Published; no new installation or physical acceptance |
| Configuration / SD | Browser draft and recent SD display verified; retained sessions and bounded archive/export software published at `b8b7c5c5`; physical SD acceptance and durable ESP-owned configuration remain open |
| Shelly | Scoped single-channel and same-unit second-channel evidence; ordinary product control not accepted |
| RF433 | Software support; independent physical operation not qualified |
| ML DEV research | Joint-action diagnosis and paired training completed; six interaction features yielded mixed, modest improvement; no candidate promoted. Stop this synthetic tuning direction. [Receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-ml-ventilation-interaction-pilot-20261215-v1.json). Real calibration and qualified control remain open. |
| C4 | E2E V2 aborted during HTTP setup; V3 dispatch rejected, no execution |
| Primary blockers | Live cross-client save/restore, partial output startup and normal manual control still require hardware verification. |

In main `16b5a4cc`, the normal HTTP build always enabled the separate Shelly diagnostic macro. Profile changes and normal manual commands require signed owner requests. Apply activates the profile in RAM, and Save persists it to NVS. A restored profile requires Resume. Startup verifies OFF evidence for every configured endpoint before enabling transport.

Local changes pending publication load the verified NVS configuration into the panel on every client. Forms hold edits in memory and Save checks the stored generation before applying a change. The neutral wire record supplies devices, assignments, targets and equipment constraints. Display labels are generated from driver names because the journal does not store custom labels. The panel sends configuration and normal per-output commands directly over local HTTP. Network forms use the local panel from AP or LAN while the recovery AP is ready.

The local HTTP build can start Wi-Fi with UART diagnostics and e-ink disabled. Stored outputs can qualify independently for startup. The panel records RF433 OFF after explicit operator observation and transports retain their separate evidence. HTTPS commissioning and the fixed Mint boot inventory have been removed from the runtime. Isolated RF maintenance retains its three test routes. Historical reference data and host fixtures remain in their test and codec paths.

Latest source may advance for documentation alone; verify live main, installed release and daemon independently. Historical OFF/BootLocked is not current observation. Preserve private rollback and scope. [Supervisor resume](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_SUPERVISOR_RESUME.md) owns precise continuation and evidence. [C4 draft](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-climate-actual-draft-20261214-v2.json), [C4 E2E V2](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-climate-actual-e2e-20261214-v2.json).

Do not repeat passed campaigns or bypass the rejected operations. Resume material permitted work or resolve the concrete blocker through supported channels. Preserve independent Safety, endpoint identity, truthful evidence and one OutputSupervisor. No new loads or ML authority change. Full integrated product acceptance remains pending; previous C4 evidence is credited, not a separate work order.

## 2026-12-10 — historical

[Previous status](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/CURRENT_STATUS.md); [HISTORY.md](HISTORY.md).
