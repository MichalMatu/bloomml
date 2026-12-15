# BloomML — current status

Reviewed 2026-12-15. Rule controls the device and ML runs in Shadow. The [product direction](PRODUCT_DIRECTION.md) and [ML contract](ML_FIRST_CONTRACT.md) define the integrated target.

| Item | Evidence |
| --- | --- |
| Last remotely qualified software | [`1a95d276`](https://github.com/MichalMatu/bloomml/commit/1a95d276c9659816acbde78a61b0db4f18468cf6). [GitHub CI 3/3 PASS](https://github.com/MichalMatu/bloomml/actions/runs/49654886397); local full publication gate 15/15 PASS. A subsequent documentation-only status update does not change this software qualification identity. |
| Last recorded installed source | [`90aa184a`](https://github.com/MichalMatu/bloomml/commit/90aa184ae53b60af1253bb8c74a90469a053f93f), [installation evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s21-install-single-compiler-20261215-v1.json). Application image and unchanged partition table verified; no NVS erase or older-image reflash. The later quality/tooling changes are not installed. |
| Configuration and network | ESP returns saved NVS configuration to each client. The panel holds in-memory edits and offers one Save with a generation check. Network settings are available from the LAN or recovery AP while the recovery AP is ready. See [configuration flow](CONFIGURATION_FLOW.md). |
| Output control | Local OFF/AUTO/ON uses OutputSupervisor. Each configured endpoint qualifies for startup independently. RF433 OFF can be recorded only from operator observation. Shelly has scoped feedback evidence from an earlier build. No live output qualification in the final sensor-only profile. See [panel and API](NATIVE_ADMIN.md). |
| Datalogger | The published panel browses retained SD sessions and exports NDJSON with a 32 MiB browser limit. Complete 216-entry catalog and one complete current session (104 records, 36,596 B) verified on installed source; not all historical records. |
| ML research | Six interaction features gave mixed results in DEV. Real calibration and qualification for active control remain open. [Research receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-ml-ventilation-interaction-pilot-20261215-v1.json). |

## Skeleton cleanup — scoped software acceptance, 2026-12-15

- One canonical GCC product build with embedded HTTP panel; optional service console is not required for normal operation. CrowPanel helper builds/configures only.
- One active configuration owner, current V3 IPO profile persistence, independent Safety, atomic current-format storage and qualified RAM application. No firmware migration or rollback infrastructure; owner policy is in AGENTS.md. S20 removed the redundant fixed reference compiler validation path; the current graph semantics compiler remains. No claim that all historical compatibility identifiers or formats outside the IPO profile have been eliminated.
- [Final exact-source software evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s24-final-evidence-20261215-v1.json): local 15/15 stages, 330 frontend tests, 77 host C++ tests, 829 executed Python tests plus 7 skipped, 9 display tests, zero failures. Qualified candidate: 1,834,432 B, SHA-256 `349eab3228488ba0ad793904a75c04b0f9929f68ebc67d4bb08d8b842ab21256`. Local report: `build/quality-10dde803d4cd4bb08fda5c4e38d969b0/report.json`. Remote host configuration need not have identical optional cJSON coverage to the local cache.
- S23 reconciled pinned whole-tree lint/format (10/10 hooks) and preserved research notebook cells, metadata and outputs, with added cell IDs and reviewed unused-import cleanup. Native ESP Clang analysis uses a separate SDK-configured database with 80/80 project-source parity and zero compiler errors; diagnostic warnings remain. GCC production database unchanged. Clang toolchain configuration is experimental for firmware building; it is used only for analysis.
- [Sensor configuration persistence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s21-sensor-config-persistence-20261215-v2.json): saved sensor-only V3 profile generation 1, exact restored record after restart, cross-client readback and stale generation rejection. [Restored observation](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s21-observe-restored-profile-20261215-v2.json): clock invalid, sample not admitted, no output endpoints. The draft omitted the RTC/ClockTime source; active target evaluation is not qualified. The clock-qualified follow-up was not executed.
- [SD history](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s22-sd-history-resume-20261215-v1.json): completed catalog pagination and current session. Final read-only observation confirmed stable installed boot, SD mounted, zero write errors/drops, no output endpoints. Full archive traversal and physical media recovery are not claimed.
- [Earlier live resource evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-skeleton-s16-live-resource-observation-20261215-v1.json), installed `8aacb94a`: at 61,959 ms, 56,095 B free internal RAM, 51,155 B minimum, 29,696 B largest free block, 7,967,544 B free PSRAM, 9,356 B main-stack free. Steady internal RAM and largest-block targets passed; internal low-water below 50 KiB. No serial session needed; USB was not physically disconnected.
- S10–S15 removed 1,317 net lines, including redundant firmware release-maintenance and historical activation/persistence mechanisms. Offline research and current regression fixtures remain isolated. One development branch is the policy; nine old local branch refs and historical worktrees remain, with unique commits in some refs. Cleanup was not executed; no destructive follow-up is authorized by this closeout.

## Remaining acceptance

- Installed source differs from the remotely qualified source. The sensor-only profile is preserved; no new flash is claimed. Exact final image installation and readback are a separate device operation.
- Clock-qualified sensor sampling and target evaluation; independent output startup and per-device physical control on both transports, with genuine physical observations.
- Physical USB-independent power/restart, Wi-Fi loss/recovery, SD loss/recovery; complete historical record traversal if required. Catalog latency remains an observation.
- Local historical ref/worktree maintenance remains open. ML remains Shadow pending separate qualification.

See [verification plan](TEST_LAB.md). This is scoped software/skeleton acceptance with tracked hardware gaps, not full product, hardware or active ML qualification.

## 2026-12-10 — historical

[Previous status](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/CURRENT_STATUS.md) and [project history](HISTORY.md).
