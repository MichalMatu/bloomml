# BloomML — current status

Reviewed 2026-12-15. Rule controls the device and ML runs in Shadow. The [product direction](PRODUCT_DIRECTION.md) and [ML contract](ML_FIRST_CONTRACT.md) define the integrated target.

| Item | Evidence |
| --- | --- |
| Last published product implementation | [`faf12ab8`](https://github.com/MichalMatu/bloomml/commit/faf12ab8e86ac15f70ca9c12ee5947b8261733ca). Publication gate and separate normal HTTP ESP-IDF build passed. |
| Last recorded installed source | [`63c64d04`](https://github.com/MichalMatu/bloomml/commit/63c64d04dbba2832be5ed5a70e88b0b32ae4bf85), from the [2026-12-15 read-only acceptance record](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-owner-install-readonly-acceptance-20261215-v1.json). |
| Configuration and network | ESP returns the saved NVS configuration to each client. The panel holds in-memory edits and offers one Save with a generation check. Network settings are available from the LAN or recovery AP while the recovery AP is ready. See [configuration flow](CONFIGURATION_FLOW.md). |
| Output control | Local OFF/AUTO/ON uses OutputSupervisor. Each configured endpoint qualifies for startup independently. RF433 OFF can be recorded from operator observation. Shelly has scoped feedback evidence from an earlier build. See [panel and API](NATIVE_ADMIN.md). |
| Datalogger | The published panel browses retained SD sessions and exports NDJSON with a 32 MiB browser limit. Completeness on the device still needs verification. |
| ML research | Six interaction features gave mixed results in DEV. Real calibration and qualification for active control remain open. [Research receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-ml-ventilation-interaction-pilot-20261215-v1.json). |

Device acceptance for `faf12ab8` still needs exact-build evidence for cross-client save and restart, independent output startup, per-device control and physical observations on both transports, and retained SD history. See the [verification plan](TEST_LAB.md).

## 2026-12-10 — historical

[Previous status](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/CURRENT_STATUS.md) and [project history](HISTORY.md).
