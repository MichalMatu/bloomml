# BloomML — current status

Reviewed 2026-12-15. Rule controls the device and ML runs in Shadow. The [product direction](PRODUCT_DIRECTION.md) and [ML contract](ML_FIRST_CONTRACT.md) define the integrated target.

| Item | Evidence |
| --- | --- |
| Last published product implementation | [`8aacb94a`](https://github.com/MichalMatu/bloomml/commit/8aacb94a8ecdf6422c1aad68d93286908a03cbeb). Full publication gate 15/15 PASS, including normal HTTP ESP-IDF build. |
| Last recorded installed source | [`8aacb94a`](https://github.com/MichalMatu/bloomml/commit/8aacb94a8ecdf6422c1aad68d93286908a03cbeb), [installation evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s16-install-qualified-current-20261215-v1.json). Application image and unchanged partition table verified; no NVS erase or older-image reflash. |
| Configuration and network | ESP returns the saved NVS configuration to each client. The panel holds in-memory edits and offers one Save with a generation check. Network settings are available from the LAN or recovery AP while the recovery AP is ready. See [configuration flow](CONFIGURATION_FLOW.md). |
| Output control | Local OFF/AUTO/ON uses OutputSupervisor. Each configured endpoint qualifies for startup independently. RF433 OFF can be recorded from operator observation. Shelly has scoped feedback evidence from an earlier build. See [panel and API](NATIVE_ADMIN.md). |
| Datalogger | The published panel browses retained SD sessions and exports NDJSON with a 32 MiB browser limit. Completeness on the device still needs verification. |
| ML research | Six interaction features gave mixed results in DEV. Real calibration and qualification for active control remain open. [Research receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-ml-ventilation-interaction-pilot-20261215-v1.json). |

## Skeleton cleanup — scoped acceptance, 2026-12-15

- One canonical product build with embedded HTTP panel; optional service console is not required for normal operation. CrowPanel helper builds/configures only.
- One active configuration owner, current V3 persistence only, independent Safety, atomic current-format storage and qualified RAM application. No firmware migration or rollback infrastructure; owner policy is in AGENTS.md.
- Exact installed release: normal HTTP, empty saved configuration, generation 0, no configured outputs, output readiness false, Rule authority unchanged. No physical output qualification is claimed.
- [Live read-only evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s16-live-resource-observation-20261215-v1.json): stable boot, continuing control cycle, SD mounted with zero write errors/drops, Wi-Fi IP ready. At 61,959 ms: 56,095 B free internal RAM, 51,155 B minimum recorded internal RAM, 29,696 B largest internal free block, 7,967,544 B free PSRAM, 9,356 B main-stack free. The steady internal RAM and largest-block targets passed; internal low-water was below 50 KiB. No serial session was needed for this observation.
- S10–S15 removed 1,317 net lines, including redundant firmware release-maintenance and historical activation/persistence mechanisms. Offline research and current regression fixtures remain isolated. One development branch is the policy; historical local branch/worktree residue has not been removed.

Remaining device acceptance: physical USB-independent power/restart, Wi-Fi/SD loss and recovery, cross-client save and restart, independent output startup, per-device control and physical observations on both transports, retained SD history completeness. Remote CI execution was not performed. ML remains Shadow pending separate qualification. See [verification plan](TEST_LAB.md). This is skeleton acceptance, not full product or hardware acceptance.

## 2026-12-10 — historical

[Previous status](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/CURRENT_STATUS.md) and [project history](HISTORY.md).
