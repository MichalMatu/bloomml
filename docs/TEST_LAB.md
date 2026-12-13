# BloomML Test Lab — integration plan and scope

**2026-12-13 native MVP candidate:** focused complete-record SD tail, bounded read-only HTTP bridge, history parsing/range/gap/export, fresh draft and role-first outputs, current active goals/diagnostics and browser checks are software evidence. Include the new Datalogger in the desktop/mobile light/dark layout matrix (36 cells). Existing full publication gate remains required once on exact clean source. Live SD and local/ESP acceptance separate; no H1/H2/H3 upgrade or new physical authority.

Active verification: [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) and PROJECT_ROADMAP. Reuse host/Stage13/replay/fault suites; add missing partial inventory, optional-goal, coupled objective, adaptation/persistence and quality checks. Older TL receipts and scope-specific next steps below are historical evidence. Hardware gates unchanged.


Current entrypoints: make test-lab (virtual HIL, fault/safety, IPO, sensor
recovery and replay), make test-lab-stage13 (optional real-model parity),
make test-lab-native-admin (native HTTPS/Shelly host boundary). They are
software-only. TL06 remains scoped, TL07 inference-only CLOSED_SCOPED,
H1 PARTIAL, H2/H3 NOT ADMITTED. Native hardware acceptance is HOLD.
Historical initial baseline: c94141c.

2026-12-10: stabilization CLOSED_SCOPED, retained 90% BLE observed continuity PASS in the last 30-minute and integrated 15-minute windows; per-channel Shelly availability remains partial. Do not treat this as H1 closure or repeat nominal soaks without regression. Historical C2 compiler evidence: 8192 cases plus full regression ([checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md)). Active status and work order are owned by [CURRENT_STATUS.md](CURRENT_STATUS.md) and [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md); Owner-authorized native MVP U1–U5 qualification active. See CURRENT_STATUS.md for exact evidence; historical next-action text below is not active.

## Active test inventory

P1 adds `ipo_product_integration_tests` to the existing host+cJSON Lab group: real JSON decoder, C2 plan, input selection, equipment mapping, Rule goal diagnostics, activation transaction and production journal against the existing fake NVS API. No physical transport; fake gate only within the host fixture. The C2 matrix and M03–M06 fixtures are retained, not new experiments. See [P1/C4 boundary](P1_BACKEND_INTEGRATION.md).

Run `make test-lab-index` for the derived machine-readable catalog: classes, owning domains, environments, entrypoints, evidence types and Makefile CTest groups. The Makefile and CMake/pytest remain registration authorities.

Lab variants verify exact CTest registration after build, rejecting missing, extra, duplicate, disabled or commandless entries. Python lab suites verify nonempty offline collection of the specified files. Collection is not execution. Host/virtual HIL, replay, model parity, frontend, firmware compilation and physical HIL are distinct evidence classes. No host PASS qualifies hardware or ML production admission. Existing qualification criteria and hardware authorization are unchanged. Historical receipts below are not active test instructions.

## 2026-12-10 — retained 90% BLE scan duty and integrated continuity checkpoint (H1 PARTIAL)

Installed source `1359eea23b5cdde5771f837d5aa490ce40cc0b9b`, app `build/ble-scan-duty90-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `2c009cd68886365de8a99d79182262e06886abd6c9054a88437d09f37633f24e`, 1805904 B, 57% partition free. Immediate rollback source `132c5cd149cbd5df69f5ec7c7f9116356d1686b1`, app `build/ble-scan-duty83-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `14572d2be6cc8c7b38839a774869e3c2705c85cdab8d04ffa0840fa9d674c352`. Exact model, partition and eight assets verified; guarded app-only installation and locked boot PASS. [Install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-install-20261210-v1.json).

- Retain 60/54 ms (nominal 90%, not measured radio airtime). The matched 600 s test: 121/121 fresh for all five signals, TP357/Xiaomi accepted deltas 185/94, boot maximum valid gaps 23.445/20.075 s, status p95 79.2 ms/max 109.1 ms, discovery max 87.6 ms, zero unsupported objects since boot at that point. CONTINUITY_OBSERVED_PASS and METADATA_CLASSIFICATION_PASS in that window. [Short receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-live-20261210-v1.json).
- Extended 1800 s on same boot 00000000d16a3cc5: 361/361 fresh all signals, ESP ping 31/31, TP357/Xiaomi accepted deltas 541/299 vs 467/265 at 83%; maximum gaps 23.445/20.075 s vs 29.784/30.083 s at 83%. Both 90% maximum gaps were already present at extended-window entry and did not increase. Status p95 73.3 ms/max 225.3 ms vs 86.0/496.7 ms at 83%; no HTTP errors or application scanner/registry drops. CONTINUITY_OBSERVED_PASS. Two unsupported Xiaomi objects accumulated between the short and extended windows, none during the extended window; METADATA_CLASSIFICATION_NOT_QUALIFIED under strict boot-local criterion. Evidence `build/ble-scan-duty90-extended-20261210-v1/observations.ndjson`, SHA256 `1e7db2fd34019638374c76e31c36257a5b74460d2c7573f2841daa8be36ce208`. [Extended receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-extended-20261210-v1.json).
- Integrated 900 s, same boot: direct and loopback bridge status 181/181 each, all five signals fresh at all samples on both paths; network and Shelly schema 37/37 each per path, ESP ping 37/37, BLE discovery 181/181. At least one Shelly meter available at every sampled read on both paths; schema success is not physical output acknowledgement. TP357/Xiaomi accepted deltas 303/152, max gaps 23.445/24.069 s, zero TP357 rejects, Xiaomi 149 metadata-only and two unsupported rejects (four unsupported since boot). Status max direct 156.8 ms/bridge 508.5 ms, discovery max 169.2 ms. No HTTP errors or scanner/registry drops. INTEGRATED_OBSERVED_PASS. Evidence `build/ble-duty90-integrated-20261210-v1/observations.ndjson`, SHA256 `48a8b3f61ba856497cad7ba83e6825ad8f305faf0b07eecd5e3298511d129a6f`. [Integrated receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-duty90-integrated-20261210-v1.json).
- Selected 90% based on measured extended and integrated observations, not a proof of all-environment reliability. Stop scan-duty tuning absent material regression. Remaining scoped work: bounded target-only diagnostic capture of unsupported BTHome object IDs/payloads, preserving strict decoder acceptance and true timestamps; do not broaden decoder based on speculation. Preserve read-only discovery, Rule authority, ML Shadow, strict LampSafety, 30 s freshness, boot lock. No network reconfiguration, physical output command, UI tool-block bypass, or H2/H3 admission. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED.

- Integrated per-channel Shelly availability counts (logical channel, available): {"bridge": {"(0, True)": 37, "(1, False)": 10, "(1, True)": 27}, "direct": {"(0, True)": 37, "(1, False)": 14, "(1, True)": 23}}. No physical output acknowledgement inferred.

## 2026-12-10 — BLE scan duty and early filtering checkpoint (H1 PARTIAL)

Installed source `132c5cd149cbd5df69f5ec7c7f9116356d1686b1`, app `build/ble-scan-duty83-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `14572d2be6cc8c7b38839a774869e3c2705c85cdab8d04ffa0840fa9d674c352`, 1805904 B, 57% partition free. Immediate rollback source `ab61953a4d0b0d65cb843dd4a82c301f2a802240`, app `build/ble-scan-duty75-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `4e3c740936ca38230e64c62881bce3c7a6e55a021da5cdd96b1658329cc3997d`. Matched model, partition and eight assets verified. [Guarded install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty83-install-20261210-v1.json).

- BTHome observer reason counters a050f0e and parser compatibility 8c04d3c distinguish metadata-only advertisements from complete climate measurements. Unsupported/truncated/encrypted payloads still fail closed. Scanner counters ffaf471 and early immutable MAC filter 4360035 avoid the control-state mutex for unrelated advertisements; discovery remains independent and active. Focused tests and publication gates PASS.
- Matched 600 s windows, accepted deltas TP357/Xiaomi and maximum valid gaps: 60/30 ms (50%) 109/50, 30.713/44.136 s; 60/45 ms (75%, ab61953) 158/78, 24.569/30.101 s; 60/50 ms (83%, 132c5cd) 179/94, 18.127/18.055 s. Each 121 paired samples, no HTTP errors or application scanner/registry drops. At 83%, 121/121 all five signals fresh; CONTINUITY_OBSERVED_PASS for that window only. Metadata classification not qualified due to one prior unsupported object. Nominal duty is not a measured radio airtime fraction. Earlier 160/80 candidate regressed and was reverted.
- Extended 1800 s, same boot 0000000020a90fee: 361/361 all five signals fresh, ESP ping 31/31, no HTTP errors, resets, scanner or registry drops; TP357 467 accepted delta, zero rejects, max 29.784 s; Xiaomi 265 accepted delta, max 30.083 s, 255 metadata-only and two unsupported rejects during window (three unsupported since boot). 35005 of 35994 advertisements unrelated (97.25%). Status p95 86.0 ms, max 496.7 ms; discovery max 207.3 ms. CONTINUITY_NOT_QUALIFIED; METADATA_CLASSIFICATION_NOT_QUALIFIED. [Extended receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty83-extended-20261210-v1.json).
- Exact extended raw evidence recovered at actual path `build/ble-scan-duty83-extended-20263610-v1/observations.ndjson` (task's broad string replacement accidentally altered date digits), SHA256 `86209516ab56ad6961446f34096579fe7e6e5c561e65609094407942c73d56e2`. TP357 max gap around samples 114–116 without any new packet or reject before recovery; Xiaomi unsupported events at sample 254, maximum gap at 343 with no corresponding unsupported increment. No evidence that these unsupported objects caused the maximum gap. RF/controller loss or transmitter cadence not established. [Recovery receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-duty83-evidence-recovery-20261210-v1.json).
- Retain 83% installed as best measured candidate, not qualified production acceptance. Next controlled experiment can evaluate 60/54 ms (90%) against the retained 83% baseline, with exact rollback, matched profile, BLE gaps and Wi-Fi latency/ping gates; do not extend freshness or enable output authority. Further diagnostic work should capture only bounded target unsupported-object evidence without changing decoder acceptance, and preserve discovery API. Keep Rule authority, ML Shadow, strict LampSafety, 30 s freshness, boot lock. UI tool-block remains; no bypass. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED.

## 2026-12-09 — confirmed TP357 8738 rebind checkpoint (H1 PARTIAL)

Operator confirmed the representative inside placement of 8738. The fixed CrowPanel deployment profile now binds B8:59:CE:33:87:38 instead of F7:5F:8D:0F:76:20; Xiaomi unchanged. Source `1f88497165daece4ac4da9fc4d3817c70df38189`; identity/freshness regression and full publication gate PASS. Installed app `build/inside-tp357-8738-exact-20261209-v1/growbox_ml_controller.bin`, SHA256 `0c35f563923a3eb1422ff54598568be04cf8db5eb520b85b883d1a5300af633b`, 1804656 B, 57% partition free. Immediate rollback `ca1d9c44b6f86f52438a0c8a65a917c10d363443`, app `build/tp357-decoder-exact-20261209-v1/growbox_ml_controller.bin`, SHA256 `f19342d2ac252b874e0f7ac4121987f14bfa5861d9aaadb05d284ec32af91952`. Exact model, partition and eight assets retained; guarded app-only installation and locked boot PASS. [Install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-inside-tp357-8738-install-20261209-v1.json).

- 181/181 paired status/discovery observations over 900 s, one boot 0000000033f3658a, no API errors or registry lock/capacity drops. Inside T/RH and CO2 fresh 181/181, outside T/RH fresh 178/181. 8738: 136 accepted delta, zero rejected, maximum valid gap 33.907 s; old 7620: 80 accepted delta, maximum 86.025 s. Both inside and overall continuity NOT QUALIFIED against the unchanged 30 s limit. [Continuity receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-inside-tp357-8738-continuity-20261209-v1.json).
- Offline correlation: at samples 65–66, 8738 registry packet/accepted counters were unchanged during the gap, then advanced; no observed decoder rejection. The earlier status snapshot was 29.310 s old while discovery showed 30.057 s; periodic fresh status samples do not prove uninterrupted freshness. For Xiaomi, three unavailable snapshots; 93 rejected since boot, 76 accepted delta, 34.092 s max valid gap. Some advertisements arrived during stale intervals but did not yield complete valid climate measurements. Aggregate rejects do not distinguish absent service data, unsupported objects, encrypted/truncated data or missing measurements; not a measured RF loss rate. [Correlation receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-inside-tp357-8738-gap-analysis-20261209-v1.json).
- Keep 8738 installed; retain observations in build/inside-tp357-8738-continuity-20261209-v1/observations.ndjson. Next discriminating work: inspect bounded observer-only BTHome rejection-reason diagnostics and existing scan evidence; do not broaden decoder acceptance, tune scanning blindly, or repeat nominal soak without a material change. Preserve strict LampSafety, 30 s freshness, Rule authority, ML Shadow, output lock and closed IPO activation. UI remains tool-blocked; no bypass. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED.

## 2026-12-09 — BLE discovery and TP35x decoder checkpoint (H1 PARTIAL)

Installed source `ca1d9c44b6f86f52438a0c8a65a917c10d363443`, app `build/tp357-decoder-exact-20261209-v1/growbox_ml_controller.bin`, SHA256 `f19342d2ac252b874e0f7ac4121987f14bfa5861d9aaadb05d284ec32af91952`, 1804656 B, 57% partition free. Immediate rollback `67b74c647fdb775d242a5fea55b43d213d2be7bd`, app `build/ble-discovery-backend-20261209-v1/growbox_ml_controller.bin`, SHA256 `84a4d027b6de127b0327706196799ef4fd44a3649296849d8ce02ea8f869a195`. Retain both, prior rollback images, exact model and eight-asset package. Guarded app-only installation passed exact baseline, locked boot and assets. [Install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-tp357-decoder-install-20261209-v1.json).

- Bounded passive BLE discovery published 67b74c6: twelve boot-local entries, full observed MAC and address type, accepted/rejected counters, RSSI, actual measurement ages, maximum valid gap, reported battery, explicit capacity/lock drops; separate nonblocking observer guard; no scan duty or control authority change. GET /api/v1/ble/discovery and exact dev bridge allowlist. 206/206 web tests and normal quality gate PASS. UI integration not completed (tool-blocked); no new UI claimed or installed.
- Decoder ca1d9c4 distinguishes observed six-byte TP357 and seven-byte TP357S manufacturer formats from the eight-byte legacy fixture. Two-bit battery categories map to approximate 1/50/100 or unknown, not measured percentages. Six distinct real payloads from all five thermometers retained as regression fixtures; focused 4/4 and full publication gate PASS. [Real-frame replay](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-tp357-real-frame-qualification-20261209-v1.json).
- Live decoder validation PASS, 61 paired discovery/status observations over 300 s, same boot 000000009b876949, no HTTP error, scanning true, zero capacity and lock drops. All five TP35x had valid samples and zero rejected packets. Accepted deltas / maximum valid gap since first seen / approximate battery: 0715 (B8:59:CE:32:07:15) 54 / 26.427 s / full; 8738 (B8:59:CE:33:87:38) 52 / 26.531 s / full; 6B7B 52 / 32.778 s / low; C787 50 / 32.878 s / medium; active 7620 (F7:5F:8D:0F:76:20) 27 / 36.986 s / medium. Xiaomi 23 accepted delta, maximum 58.182 s gap, 46 rejected since boot (not established RF packet loss). CO2 fresh 61/61, inside T/RH 58/61, outside T/RH 56/61. Supervisor boot_locked and output_ready false throughout. Decoder PASS is not continuity qualification. [Live receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-tp357-decoder-live-validation-20261209-v1.json).
- Preserve local observations in build/ble-discovery-live-comparison-20261209-v1/observations.ndjson, build/tp357-real-frame-qualification-20261209-v1/summary.log and build/tp357-decoder-live-validation-20261209-v1/observations.ndjson. 8738 and 0715 are strong replacement candidates, not qualified safety sensors by RSSI alone. Operator confirmation of actual representative inside/safety placement required before any rebind. Current active MAC unchanged. No repeated nominal soaks, arbitrary timeout/scan tuning, or UI-block circumvention. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. No new output authority; existing deferred gates remain.

## 2026-12-07 — Wi-Fi recovery and clock qualification boundary

R1/R2 production-consumed recovery helper regression and negative control passed, actual station/provisioning TUs compiled. R3 actual Wi-Fi NVS adapter with scoped fake faults: six legacy failure reproductions, 27 regression cases with active assertions, owner decision negative control, target compile and standard repository gates passed. Source bbec718 installed using guarded exact-image path, locked boot/assets PASS. Nominal memory/timing evidence in PSRAM_MEMORY_POLICY.md. No live NVS fault injection or physical mode transition/reconnect claim. Prior image 6991ae8 RTC retention and natural hourly SNTP scoped PASS; no repeat absent regression. TL06 and TL07 statuses unchanged; no inference quality or physical output acknowledgement claim. [Installed checkpoint](https://github.com/MichalMatu/bloomml/blob/1f4b52a5c4d160c9453b1bd2ffee3c4aae69212a/.agent/handoffs/BLOOMML_2026-12-07_WIFI_R3_INSTALLED_CHECKPOINT.md).

## Native admin offline browser regression

UX 2.0 uses the mobile sidebar-aware navigation helper and IPO tab-aware ordinary draft roundtrip. The maintained `--scenario dialog` exercises confirmation, cancel, Escape and focus for dependent draft-device deletion, with native-dialog rejection and isolated routes. Prior passed cases remain evidence for their recorded source/delta; no live API mutation or hardware qualification follows from these fixtures. Final UX2 manifest and 36 screenshot capture provenance: CURRENT_STATUS.md. Screenshot capture is not visual acceptance.


Run the maintained offline regression against a compatible current packaged native-admin
bundle using the existing local Chrome and Python Playwright, without downloads:

```sh
.venv/bin/python -m tools.check_native_admin_browser --package PATH_TO_PACKAGE --source-sha FULL_BUILD_SOURCE_SHA --manifest-sha256 EXPECTED_MANIFEST_SHA256
```

Record the exact build source separately (caller-supplied provenance), and
obtain the expected manifest digest from the build receipt. The runner verifies
the manifest and each asset, intercepts every browser request on an isolated
origin, rejects unexpected requests, and uses no live API. IPO edit/navigation,
export/import, reset and malformed-import preservation are covered at desktop
and mobile. The same runner covers inventory partial meter failure, full
disconnect, malformed status and recovery without inferred physical acknowledgement,
16 layout cases (four tabs, desktop/mobile, light/dark), and Network scan
invalidation on disconnect/recovery. Use repeated `--scenario ipo`,
`--scenario inventory`, `--scenario layout` or `--scenario network` to select
focused checks; the default runs all four. New negative cases require the
corresponding corrected source bundle. No firmware or hardware acceptance is implied. Existing
`tools/check_local_network_browser.py` remains the separate network simulation.

## TL01 inventory
- Virtual HIL (host): scripted input, virtual timestamps, shadow provider, role sink.
- Deterministic fake runtime: existing timestamp-driven scenario generator.
- Fault soak: stale/invalid/unavailable input, actuator rejects, latch/recovery.
- Runtime parity: Python replay fixtures and real C++ runtime.
- M06 vertical: real JSON decoder, graph selection, schedule, Rule, configured supervisor, fake transport, execution telemetry.
- LampSafety and IPO transaction/journal: component tests, not independent hardware qualification.
- Research v4/v5 simulator and MPC are separate from production climate-v6.

## TL02/TL03 initial slice
Reuse the M06 vertical fixture; record every attempted endpoint/state and compare Rule vs ML Shadow with valid, failed and nonfinite inference and recovery. No second Process or physical transport. make test-lab groups existing host gates in one reusable LAB_BUILD_DIR (separate from ordinary host tests); cJSON from an existing ESP-IDF checkout is mandatory. Individual impacted tests remain the fast path. No downloads or firmware build.

## Next slices
TL02: extract scenario frames and virtual time from existing fixtures, with validity/age, schedule, device identities, deterministic seeds. TL03: structured per-tick trace of inputs, Rule, ML proposal/status, requested/resolved/attempted/observed outputs, virtual time; no fabricated physical ACK. TL04: matrix of novel cross-layer failure transitions, expected invariants, replay IDs. TL05: host-only H2 lifecycle lock/quiesce and H3 transaction denial/rollback; physical admission remains blocked by H1. TL06: timestamped SD/Shelly replay with provenance and aggregate power only. TL07: same fixtures on an explicitly isolated ESP32-S3 target; compare actual model/encoder versions, numerical tolerance, inference latency, heap/stack, watchdog and Rule invariance. Separate model/mock evidence. HIL is not Virtual HIL: hardware and real inference need exact firmware/model SHA and fresh independent isolation.

Existing ClimateInferenceProvider is the inference boundary. Do not enable MlActive or wire v4/v5 research model into climate-v6. First inventory exact deployed provider and compatible model artifacts. Keep ClosedIpoActivationGate closed, Mint boot and independent LampSafety unchanged. OutputSupervisor owns outputs. No flash, serial, RF, relay writes or production changes in initial Lab.

## TL02/TL03 scenario and trace slice
Host-only adapters live in test/lab/. ScenarioFrame separates raw inputs, virtual time and fake transport faults. Trace v1 emits one NDJSON record per tick, with raw vs selected input, Rule and shadow proposal, execution known mask, requested/resolved/attempted/observed endpoint truth. C++ compares full attempted commands including time, source, reason and transport result; trace validator compares per-cycle Rule/Shadow observable parity. Replay schema and general matrix are subsequent slices; this is four Mint scenarios, not real inference or hardware.

## TL04 thermal matrix slice
Nine additional virtual thermal frames use the real LampSafety and configured supervisor in Rule and fake ML Shadow. Exact trip and recovery boundaries, stale interruption, old deadline rejection and retrip; no physical claims. The trace is an observer reconstruction: on failed cycles the sink may substitute a fail-safe envelope internally, so context intents are not proof of the final safety envelope. Further trace refinement and independent hardware admission remain open.

## TL05 host lifecycle/activation slice
Exercise the real lifecycle executor, AutomationOff, runtime fault containment and resolver alongside the existing transaction with fake journal and test-only gate. Disabled can retain the scheduled lamp; deny until completed simulated OFF commands and explicit synthetic isolation. Rollback failure must quarantine, block normal commands after end(), and preserve independent safety priority. No claim of physical quiescence, real authentication, native NVS or production gate readiness. H1/H2/H3 physical gates remain unchanged.

## TL06 offline replay preparation
The existing calibration importer intentionally drops stale samples; the Lab adapter instead preserves missing/stale input frames and original sample intervals. Reuse the existing output-v2 decoder. `python -m tools.test_lab_replay --sd copied.JL [--meter copied.ndjson]` exports versioned input evidence with SHA256. Meter input explicitly uses unix_ms and apower; it remains a separate aggregate stream, not endpoint ACK. Duplicate JSON keys are rejected at every nesting level in SD, meter and serial records to avoid silently overwritten evidence. No implicit clock alignment, gap interpolation, invented targets, full runtime replay or real model qualification. A copied real capture, profile identity and verified synchronization are still needed before the C++ scenario bridge and hardware comparison.

## TL07 Stage13 host inference
Use the existing Stage13 Compat weights, not the legacy 128/15 EnvironmentModel. The current 44/6 contract matches its metadata; six added effective-action inputs were migrated with zero weights, not retrained. Generate an untracked C++ fixture from SHA-verified NPZ and validated canonical trace inputs. Compare real portable NumPy vs C++ inference on the 12 canonical vectors and verify real Process Rule/Shadow authority on four virtual ticks. No firmware or real HIL claim; integration with the full configured IPO trace and ESP32 timing/memory remain subsequent gates.

## TL07 configured IPO Stage13 slice
Optional `make test-lab-stage13` generates verified model weights, enables the existing IPO host fixture and compares real Stage13 Shadow against the same Rule scenarios. Four fault and nine thermal frames; every fake transport attempt must be identical to Rule. Model diagnostics remain separate from fake inference-failure fixtures. The default `make test-lab` disables the optional model binding. No production wiring or hardware proof.

## TL07 isolated ESP32-S3 benchmark
Separate ESP-IDF project under test/lab/esp32; no production component, output supervisor, RF, GPIO, BLE, sensor or NVS application binding. Reuse the same Stage13 provider and generated verified fixture. Run 1200 inference calls, 12 canonical vectors repeated, compare against NumPy tolerance 2e-5, report latency percentiles in microseconds, internal heap/PSRAM and stack high-water mark. These are isolated application metrics, not loaded production runtime performance. Generate weights with the existing Python fixture generator; export BLOOMML_LAB_STAGE13_DIR as the absolute generated-header directory (available during ESP-IDF component discovery). Configure IDF_TARGET=esp32s3 and build with a separate build directory and sdkconfig. PSRAM readings are meaningful only when PSRAM is enabled; this isolated build does not qualify production memory usage. Build only under current authorization. Never flash or open serial until the operator explicitly approves the target and independent output isolation is freshly confirmed. The standalone benchmark described in this section has no recorded hardware result; the distinct real-input CrowPanel results below do not qualify it.

## TL07 real-input CrowPanel Shadow candidate
The operator confirms the connected ESP32-S3 is the designated test board with SCD41, RTC, RF433 and safe test sockets. Use the existing real-input CrowPanel firmware composition, not the standalone benchmark image. Share the portable Stage13 provider with host and isolated lab; only an explicit generated-header environment opt-in binds it in real-input firmware. Default Rule config unchanged; Shadow remains non-authoritative. The runtime control owner owns inference and constant-space timing metrics; existing telemetry reporter emits model SHA, calls/failures and latency without changing SD schema. First build retains real outputs and thermal test disabled; existing sensors, clock, SD and display remain enabled as configured. No device write in build task. Before flashing verify correct port, a recoverable baseline image, exact candidate hash and configuration. Native NVS fault/recovery and IPO activation remain out of scope.

## TL07 hardware observation correction
First CrowPanel Shadow flash (5710262) verified and strict 300 s sensor/SD soak passed, but only one inference (1029 us). With unavailable physical transport, the control loop latched an actuator failure and subsequently skipped Process entirely; default decision mode in these cycles was Rule, not a controller mode switch. Do not clear the fault or fake transport completion. Explicit Lab-only fault observation, enabled only when real transport is unavailable, keeps fail-safe first, preserves its status and latch, samples existing inputs and evaluates the existing Process without sending normal commands. Execution remains unknown; estimated execution is reconciled with an empty known mask. Host fixture checks identical output attempts with observation off/on. Production default unchanged. The pre-flash logs also recorded SCD41 age 4066590 ms despite sample/available flags; this is a separate unresolved sensor recovery issue. One-shot recovery is never rearmed after a successful measurement, a code finding requiring its own regression; the cause of the original stall is not established.

## TL07 real-input Shadow hardware result
Exact deployed source cfed3bbddbfeed143963a9b2ac34bd4a1a064e6e, model Stage13 Compat SHA256 f8e0cda505821806d7ff3d4d01d0da5c319682608c09d25381bb4e5a442431c4. Local Agent receipt la-bloomml-testlab-tl07-live-shadow-hardware-20261203-v2: strict 300 s PASS, 281 actual model calls, zero inference failures, mean 348 us, max 1025 us, 29 telemetry records, 33 SD writes, no reset/disconnect, minimum internal heap 197800 B, PSRAM 8352244 B, stack 7840 B, maximum SCD41 age 4050 ms. Real outputs disabled, ML non-authoritative. This qualifies bounded live inference and observed resource use, not ML control accuracy, independent output acknowledgement or ESP32 canonical-vector numerical parity. H1 remains partial; H2/H3 not admitted. Recovery image d10d549 was rebuilt from historical source and its partition table matches, but restore not exercised.

## SCD41 recovery rearm
The host regression compiles the actual Scd41InsideSource against scripted driver stubs. Reproduces the second no-data outage after a successful recovery; confirms one attempt per outage, valid new measurement rearming, invalid/error reads not rearming, and cached age not being reset by recovery. Minimal fix resets the one-shot flag only on a plausible new measurement. No repeated restart on an ongoing outage, no change to age/selection contract or sensor commands, no new physical qualification. Original stall cause remains unknown; persistent no-data after one recovery requires separate design and bounded retry analysis.

## Native canonical parity and sensor recovery build
The opt-in CrowPanel Shadow owner runs the same 12-vector NumPy parity helper as the host test once at construction (72 comparisons, tolerance 2e-5). It is separately reported in serial telemetry and not counted as live inference. SCD41 recovery-attempt counter is reported in the Lab without a storage schema change. Combine this diagnostic with the already red/green-qualified SCD41 rearm fix in one incremental firmware build; no physical output enable, no device access in the build. ESP32 canonical parity and real SCD41 recovery remain unqualified until observed on device; a clean nominal soak alone does not demonstrate recovery under an actual fault.

## TL07 native result — CLOSED_SCOPED (inference only)
Source published on main 465310e230a5c6c68069beda14487657329447c7; exact deployed local candidate a1552f425cecaa941532d1251d8b2b4ca387038a, app SHA256 20742efd1a8ccaa9a702d549bc86f767201417900d0d62e84a7ab28e15f8429f. Exact changed blobs and tree verified before app-only flash. Model SHA256 f8e0cda505821806d7ff3d4d01d0da5c319682608c09d25381bb4e5a442431c4. Receipt la-bloomml-testlab-tl07-native-parity-scd41-hardware-20261203-v1 DONE, exit 0. Canonical 12 vectors / 72 outputs: max absolute delta 2.38418579e-7 vs tolerance 2e-5 (host 1.56462e-7). Strict 300 s nominal soak: 281 live calls, 0 failures, mean 356 us, max 1090 us, 29 telemetry records, 26 post-startup, 33 SD writes, no reset, disconnect, output violation or sensor/SD error. Minimum internal heap 197656 B, PSRAM 8352244 B, stack watermark 7840 B. Maximum age SCD41 4050 ms, TP357 2589 ms, Xiaomi 3981 ms. Actual SCD41 recovery attempts 0: nominal validation only, host regression covers simulated faults, no physical fault was injected. Live ML remains non-authoritative; real outputs disabled. Numerical agreement is not a measure of model quality or evidence of real control performance. No percentile qualification or actual independent receiver ACK. The tested historical app includes the SCD41 rearm fix; installed firmware has since advanced; see the current resumption point in NEXT_CHAT.md. Do not reflash or repeat passed tests without a targeted regression.

Remaining: TL06 copied SD and independent aggregate Shelly data with provenance (no invented synchronization or per-endpoint ACK); full real replay and ML decision quality; physical H1 fault/thermal/receiver qualification; operator-owned native NVS follow-up. H2/H3 NOT ADMITTED. Preserve all prior evidence and keep ClosedIpoActivationGate closed.

## TL06 real SD prefix and serial crosscheck
Receipt la-bloomml-testlab-tl06-sd-prefix-replay-20261203-v1 DONE: read-only CRC-checked 16384-byte prefix of session 10f5e679 (firmware a1552f4), 16345 complete-line bytes SHA256 73b04e2eca907d38690d3a6c0fd605cf4a77152b9ff101c6d5783e8a76bf6ebd. Not a complete file. Seven chunks required a retry; logger reported no write/queue errors during the read. Receipt la-bloomml-testlab-tl06-sd-console-crosscheck-20261203-v1: 25 exact uptime matches, 793 comparisons, zero mismatches; intervals 10400–10420 ms. Logged IO states 2 then 3 (fault containment; not a successful physical command). No independent endpoint observation. A separate boot session with the same firmware exists; reset cause not established by this capture. Preserve original bytes and provenance locally, do not publish raw captures.

The reusable offline command is python -m tools.test_lab_replay --sd copied.JL --serial matching-soak.ndjson. It preserves logged input/controller/ML arrays without inventing features, and compares exact matching sample times, firmware, recorded RTC, measurements, selected logged controller and supervisor fields, including requested fan/humidifier. Actual device prefix recheck: 843 comparisons (50 additional requested-level comparisons), zero mismatches. Missing matching samples or differing fields fail the command. No external clock alignment or per-endpoint ACK. Shelly GET unavailable at historical address. TL06 SD import and snapshot consistency are scoped PASS; full controller replay, meter correlation and ML decision quality remain open.

## Reproducible Test Lab commands

Use an existing toolchain; no downloads. Set LAB_CJSON_SOURCE_DIR to the existing
ESP-IDF cJSON directory (or source IDF_PATH). Run the variants sequentially,
not as concurrent goals against one cache. LAB_BUILD_DIR defaults to
build/host-lab and is separate from ordinary HOST_BUILD_DIR. Each variant
explicitly selects/clears optional Stage13 and host crypto settings.

- make test-lab PYTHON=.venv/bin/python: nine named host suites (including BLE diagnostics) plus Python
  replay/crosscheck (14 cases after firmware identity regression).
- make test-lab-stage13 with the same variables: two real-model suites, with
  generated verified weights and no model training.
- make test-lab-native-admin with the same variables and explicit
  LAB_MBEDTLS_INCLUDE and LAB_MBEDCRYPTO_LIBRARY: 24 named C++ host suites
  including real mbedcrypto password tests, plus native asset/bootstrap/status
  Python tests. Missing cJSON or crypto inputs fail closed, not skip. No
  ESP32 listener, hardware, real credentials or physical switching.

Each gate verifies exact CTest registration using a checked subprocess and
then executes the selected tests with --no-tests=error. A normal host gate
does not silently inherit Lab options. This is not a full firmware or
browser qualification; use the affected locked firmware compile separately.

Crosscheck requires an exact 40-character lower-case hexadecimal source
identity; absent, unknown or abbreviated identities are rejected. Equal
firmware SHA and uptime do not prove the same boot: same_boot_verified is
false, even on a passing comparison. CLI normalizes the SD file once and
uses that same snapshot for comparison. No external meter alignment, model
quality, full replay or physical qualification is inferred.


## Test Lab scoped closeout — software entrypoints and offline diagnostics
Consolidated software gate cdb2587bee957d3a5a43e612fb422fc952d0d1a5; receipt la-bloomml-testlab-consolidated-gate-20261203-v2: 8/8 host targets, 9/9 Python tests, 2/2 optional Stage13 targets PASS. Optional target removal verified. No hardware repeat.

Existing real SD prefix only: 25/25 logged snapshots evaluated ML. Compared logged Rule-safe fan/humidifier requests with corresponding ML-safe proposals (not physical output, not raw ML scores): fan: Rule range 0.000–1.000, ML-safe range 0.000–0.546, MAE 0.443720, max difference 0.467, differing frames 24/25; humidifier: Rule range 0.000–0.000, ML-safe range 0.000–0.000, MAE 0.000000, max difference 0.000, differing frames 0/25. These are descriptive differences only. Rule is not ground truth and agreement/disagreement is not control quality. No new training, exact feature reconstruction or inference of physical load state; no external meter alignment. Fault containment was active, physical transport unavailable. Additional boot observed at SD inventory remains unexplained; the read-only console opening itself can affect some USB UART reset circuits, but causation is not established. Do not trigger resets to speculate about the cause.

Status: TL01 inventory done; TL02–TL04 scoped synthetic scenario/trace/fault matrix PASS; TL05 host lifecycle/transaction only PASS; TL06 SD import and snapshot crosscheck PASS, aggregate meter and full replay open; TL07 actual model inference host and ESP32-S3 scoped PASS. Further physical H1 requires independent fault/thermal/receiver evidence and operator-owned NVS follow-up. H2/H3 NOT ADMITTED. Do not enable ML Active or open production activation gate. Full decision quality requires a separately defined calibrated plant/real-data evaluation, not another nominal soak.

## Isolated physical I2C diagnostic references

See [test/lab/i2c_reference](../test/lab/i2c_reference/README.md) for standalone modern and legacy ESP-IDF references, build-only by default. Both reproduced the dual-device timeout before physical module replacement. Short exact-image product verification on 2026-12-05 then observed working SCD41, trusted RTC and both BLE sources. This does not change H1/H2/H3 admission or output locks.

## TL08 — local Wi-Fi HIL runner (initial API slice)

The host-side tool `python -m tools.test_lab_wifi` uses existing HTTP
admission, with USB as independent boot/image/radio evidence. No production
firmware, NVS, CSS, or network policy change. The runner must not change
host/router configuration, retrieve private credentials, proxy requests
through the controller, or use LAN configuration writes. Outputs must be
boot-locked and ML Shadow non-authoritative; verify registered USB target,
exact installed image, clean source and rollback before any hardware mutation.

- `--scenario observe --sta-address 192.168.0.19 --expected-boot BOOT`:
  read-only LAN evidence, require valid locked state and expected boot,
  confirm LAN setup admission is absent.
- `--scenario preflight --sta-address IP --expected-boot BOOT --ap-source IP`:
  direct AP-bound HTTP client and independent LAN observations of the same
  protected AP+STA state. The source must already belong to a real attached
  AP client; no automatic host network switching.
- `--scenario rollback` adds `--isolated-fixture-approved` and uses only
  synthetic random missing-network credentials, not private station secrets.
  One accepted POST, observe pending, actual station loss, failed operation,
  then three consecutive matching AP and LAN recovery observations in the
  same boot. Missing evidence, unexpected save or contradiction stops;
  never repeat the mutation automatically. This qualifies observed recovery
  and same-boot IP reappearance, not raw NVS equality or generation counters.

Subsequent TL08 slices: a dedicated isolated fixture station AP with known
test credentials and controllable loss/recovery; independent AP client
interface; mode matrix AP -> AP+STA -> STA, STA loss -> recovery AP ->
STA, and AP+STA loss/recovery. The fixture—not the household router—owns
fault stimulus. Keep a recoverable known-good fixture baseline; no change
to production AP-only admission and no unrestricted USB provisioning command.
Current Mac direct AP interface was absent at the prior check; absence is
BLOCKED, not PASS. A mock transport test is not a physical result.

## TL08 closeout — 2026-12-07 (CLOSED_SCOPED)

Published host runner `ac368a6df17e152c6be75465971192e6f8fc653c`, 19/19 focused tests and standard pre-push gate PASS (receipt la-bloomml-testlab-wifi-runner-publish-resume-20261207-v2). First push timed out, resumed same commit successfully. Live read-only API receipt la-bloomml-testlab-wifi-live-api-observe-20261207-v1 PASS on boot 0000000099458889: AP+STA, protected AP, LAN setup admission false, locked outputs and ML Shadow. AP client interface absent. Independent USB rollback preflight receipt la-bloomml-mvp-wifi-rollback-preflight-20261207-v1 observed one protected AP client, one DHCP assignment, zero leaves after boot; no wrong-profile submission. Fixture inventory receipt la-bloomml-testlab-wifi-fixture-inventory-20261207-v1: en0 active and carries controller LAN route, Ethernet en3/en4 inactive, no independent Wi-Fi candidate.

**Operator deferred backlog — do not reopen in current sprint:**

- Actual wrong-SSID candidate rejection and recovery (runner software ready, live POST not exercised).
- Actual AP-only / STA-only / AP+STA mode matrix and same-boot STA interruption/reconnect.
- Independent AP bad-password rejection and broader scan continuity qualification.
- Dedicated controllable isolated station fixture and independent AP client, automated stimulus and independent event-generation evidence. No Internet interruption, no host/router changes, no credentials export, no USB/LAN admission bypass.

Keep these cases DEFERRED / NOT QUALIFIED, not PASS. No further manual Wi-Fi tests requested in this sprint. No firmware change. Continue unrelated MVP work. H1 PARTIAL; H2/H3 not admitted; IPO closed.

## 2026-12-09 — Wi-Fi/BLE stability checkpoint (H1 PARTIAL)

Installed source `2e3b7ee018a760d97480bd4cb56e5610e1efeab0`, app `build/ble-frame-timestamp-20261209-v1/growbox_ml_controller.bin`, SHA256 `af1877365869a385cef50b8d83cc75654ec4b9138dab157e654b2072b3348a60`, 1801216 B, 57% partition free. Immediate rollback `d71d9691af705793dc9a7e38eaab5b076383aeef`, app `build/wifi-retry-matched-profile-20261209-v1/growbox_ml_controller.bin`, SHA256 `359c6ab24f82499477f78b6840ead82e4266ab5b324827d48e079f7b4cbe61d6`. Preserve both and the older H1 model and package. Exact model, installed eight-asset package and partition retained. Guarded app-only installation passed registered-port/chip, baseline/rollback, locked boot and asset checks. [Install](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-frame-install-20261209-v1.json).

- Wi-Fi retry pacing and diagnostics published d71d969; BLE ordinary IPO frame timestamp handling published 2e3b7ee. Focused and full host regressions, affected CrowPanel profile builds, normal publication gates passed. One genuinely observed preceding sample may be selected at an earlier frame timestamp, with its actual age; strict LampSafety reads and 30 s freshness gate unchanged. Rejected packets do not refresh age. No new control authority.
- Wi-Fi-only image: 60/60 direct and bridge status, ping, CO2; TP357 52/60, Xiaomi 58/60; Shelly 6/6. [Receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-wifi-retry-postinstall-continuity-20261209-v1.json).
- BLE image first five-minute window: all five climate signals fresh 60/60, ping and both status paths 60/60, one bridge Shelly HTTP 502 (5/6 valid). Separate paired read-only Shelly observations: 24/24 valid on each path, 24/24 status, max 135 ms; error not reproduced. [Climate receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-frame-postinstall-continuity-20261209-v1.json), [Shelly receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-shelly-readback-isolation-20261209-v1.json).
- Extended 919.08 s integrated observation on same boot `00000000b8648eca`: 180/180 router and ESP ping, direct and loopback HTTP 200; Shelly 36/36 valid schema per path, network status 36/36; CO2 180/180 fresh, TP357 171/180, Xiaomi 178/180; max fresh ages 29019, 27776 and 4350 ms for TP357, Xiaomi and CO2 respectively. Max status response direct 188 ms, bridge 123 ms. Locked supervisor/ML Shadow throughout. Verdict CONTINUITY_NOT_QUALIFIED; no restart observed. [Extended receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-integrated-continuity-20261209-v1.json).
- Diagnosis: HTTP/LAN and CO2 remained available in sampled intervals; BLE receive gaps or selection failures persist, and short-run improvement does not prove causation. Shelly API schema availability is not physical meter or relay acknowledgement. The original outage mechanism and 502 are not established. Do not mask failures with cached fake freshness or relax safety. Passive scanner currently 60 ms interval / 30 ms window, unchanged. No blind scan tuning or repeated nominal soaks merely to erase failure.
- Next discriminating evidence: confirm TP357 proximity and battery condition (historical battery 33%, not a current reading), then correlate actual target packet/accepted/rejected counters, ages, scan errors/restarts and lock drops with API gaps using existing telemetry or a bounded read-only observer. Previous USB opening coincided with reboot, so avoid treating serial observation as reset-free. No raw RF commands, real output activation, NVS fault injection or H2/H3 admission. H0 PASS / H1 PARTIAL / IPO CLOSED; retain prior deferred gates.

## H1 safety and freshness checkpoint — 2026-12-07

Installed source `ead1895ea048f66f9c02e0a33c47786b16bfd58a`; app `build/h1-safety-sensors-v1/growbox_ml_controller.bin`, SHA256 `162582027fee98e7faf510b5a67951ec6545b4948356028174fedadc90451569`, 1799968 B, 57% partition free. Immediate rollback `ea5f7e7bf399e73335c372f0505995d6d9d11c31`, `build/h1-mvp-network-ux-evidence-v1/growbox_ml_controller.bin`, SHA256 `dde53912549b4cf8574ddba8b9d7ada6b5ec11a68c107bd5f9e4df79bdbc69a3`. Partition, model and eight-asset package unchanged. Exact build/admission and guarded installation PASS; boot_locked, ML Shadow, IPO activation closed. [Install](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-safety-sensors-install-20261207-v1.json).

- LampSafety monotonic recovery regression reproduced (premature release), then fixed; two targeted regressions PASS, published ee20c68. Existing trip/recovery thresholds unchanged. BLE and SCD41 future-dated cached sample regressions reproduced then fixed; actual host driver tests PASS, published ead1895. Both normal publication gates PASS.
- Post-install six-sample readback: inner temperature/humidity fresh 3/6, unavailable 3/6 and recovered without reboot; CO2 and both outside signals fresh 6/6. SD mounted, zero write errors/drops, locked supervisor, no ML authority. Nominal continuous freshness FAIL, not full physical qualification. [Readback](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-safety-sensors-live-readback-20261207-v1.json).
- Same-image passive USB/API diagnostic, boot 000000007a971b73: 13/13 API snapshots all five signals fresh; TP357 13 USB observations, 7 accepted additional packets, 0 rejected (59/59 lifetime), max observed age 18847 ms, reported battery 33%; Xiaomi 10 USB observations, 4 accepted/6 rejected additional packets, max observed age 15882 ms. No reset/network change. Original TP357 outage remains unresolved; short nominal observation is not continuous acceptance. No evidence for changing timeout, scan policy or sensor calibration. [Diagnostic](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-tp357-gap-diagnostics-20261207-v1.json).
- Next safe work: offline Test Lab freshness-gap evidence/qualification tooling (existing sensor telemetry; preserve 30 s gate), distinguish raw receipt gaps from selection and unobserved intervals. Do not repeat nominal soaks merely to erase the failure. Physical stale/invalid stimulus, thermal trip/recovery, receiver evidence and native NVS remain open. No live fault injection, network changes, output commands, H2/H3 or IPO admission. Network MVP/TL08 previously CLOSED_SCOPED; final evidence audit done; deferred Wi-Fi backlog unchanged.


### H1 offline freshness evidence
Use `python -m tools.test_lab_freshness EVIDENCE.log` with the existing
`H1_SENSOR_SAMPLE`, `H1_GAP_API` and `H1_GAP_USB` JSON evidence lines from
one bounded observation. Use one receipt per analysis (no merging boots).
The fixed 30 s freshness gate is unchanged; the optional capture-gap limit
is an observation cadence threshold only. Missing/stale/invalid API evidence
fails even if later samples recover; long observation gaps are insufficient
coverage, not proof of sensor loss. Raw USB counters and ages are separate
from selected API measurements; do not align their clocks or infer exact
outage duration or causal attribution. Even a nominal result is observed
samples only, not continuous acceptance. No serial/API access in this tool.

### TL06 bounded local status/meter acquisition
Retained capture inventory receipt la-bloomml-testlab-tl06-retained-evidence-inventory-20261207-v1 found no copied SD .JL or independent aggregate meter data in project-local build/reports; one historical replay fixture only. Earlier 843 comparisons remain scoped PASS, do not repeat.
The new host-only acquisition command:
```sh
python -m tools.test_lab_meter_capture --address 192.168.0.19 --expected-boot CURRENT_BOOT --output NEW_CAPTURE.ndjson --samples 3 --interval-s 10
```
Only existing GET status and Shelly meter endpoints; same-boot bracket, locked output and Shadow gates, host receipt windows, per-channel freshness, null distinct from zero. Exclusive new output file; partial capture on failure is not a full run. No raw target identity, POST, physical switching, role inference, channel summation, independent aggregate claim, or verified clock alignment. Keep SD copy and independent meter/timebase qualification open; do not activate outputs to manufacture data. H1 PARTIAL.

## H1 / TL06 scoped software closeout — 2026-12-07

Installed firmware remains ead1895ea048f66f9c02e0a33c47786b16bfd58a; subsequent main commits are host tooling/docs only. Boot 000000007a971b73 retained in live acquisition. No new firmware, reset, network change or output command.

- Freshness analyzer published 7cb427c9e6d6febbea5fd81498e56c71e6b1ccb2; 13/13 focused tests and normal pre-push gate PASS. Replayed both retained real receipts: original six API windows FAIL (six nonfresh signal observations, TP357 temperature/humidity unavailable in three windows); subsequent thirteen windows PASS_OBSERVED_SAMPLES_ONLY, not continuous qualification. TP357 gap remains OPEN, no timeout/radio policy change.
- TL06 passive status/meter acquisition published 20d877d039120035ccf8bc08b7582d88252cbab1; 10/10 focused tests and normal pre-push gate PASS. [Live receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-testlab-tl06-passive-capture-live-20261207-v1.json): three same-boot GET-only windows, 5/6 available channel observations, all five available power readings 0 W, missing first channel-1 observation explicitly null. Channel 0 output readback true, channel 1 false when available; these are remote read-only reports, not controller actuation or qualified load-role evidence. Saved locally at build/tl06-passive-capture-live-v1/capture.ndjson, 11074 B, SHA256 a59bce83b4c06565386a1a6f08d13cabe3f8e7312d037f4c4f539b1f13e1ca35. Retain the capture before build cleanup. Independent aggregate power, external clock alignment, physical feedback and ML decision quality remain unverified. Earlier 843 SD/serial comparisons remain scoped PASS; inventory found no retained real SD copy or independent meter capture in searched project-local directories.
- Scoped safe offline work and this acquisition are complete. No repeat soaks, arbitrary radio changes or synthetic data presented as measured qualification. Remaining H1 hardware fault/thermal/receiver and native NVS gates, deferred Wi-Fi matrix and visual acceptance, independent aggregate/load-role/timebase evidence and full real-data replay/ML quality remain OPEN or DEFERRED per prior operator decisions. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. No further routine task queued; resume when new evidence or an explicitly authorized next scope is available. Keep outputs locked and Rule authoritative, ML Shadow only.
