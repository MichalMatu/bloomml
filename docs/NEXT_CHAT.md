# BloomML — current handoff (2026-12-10)

## Current resumption point — 2026-12-10 (supersedes historical installed-image statements below)

## 2026-12-10 — stabilization CLOSED_SCOPED / resume UX (operator direction)

Operator ends active stabilization sprint and resumes UX and ordinary read-only use. Retain installed 90% BLE candidate `1359eea23b5cdde5771f837d5aa490ce40cc0b9b` (exact image and rollback in preceding checkpoint). No more radio tuning, repeated qualification or new firmware installation without a material defect. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED; outputs remain locked, Rule authoritative and ML Shadow only. This is scoped sprint closure, not hardware acceptance or permission to operate actuators.

- Xiaomi BTHome advertisements may carry separate objects; metadata-only packets are expected. Current strict paired climate acceptance and actual timestamps are retained. The next investigation, only if practical symptoms recur, should evaluate independently timestamped T/RH against LampSafety and coherent-pair requirements; never refresh missing fields or merge stale values. Four boot-local unsupported objects at integrated-test end; no established continuity defect from them. Diagnostic capture deferred rather than expanding this sprint.
- Shelly integrated readback: channel 0 37/37 on each path; channel 1 23/37 direct and 27/37 bridge. Paired audit: 23 both available, 10 both unavailable, four recovered between direct/bridge reads. Nominal eight-second sequential pass period and ten-second measurement lifetime do not prove root cause. Other projects may have installed scripts; do not modify those scripts, counters, network settings or outputs. No blanket fix or claim of full availability.
- Energy counter is device-reported accumulated active energy in Wh, not consumption since BloomML started. 30849.656 Wh = 30.849656 kWh. Backend already reads `aenergy.total` without scaling. Presentation-only correction: show accumulated energy in kWh with Polish formatting, retaining raw API Wh and missing/zero semantics. No energy reset. No new firmware image or embedded asset deployment as part of this closeout.
- Next chat: read AGENTS.md and current documentation, verify actual main and agent state, start existing read-only live preview at http://localhost:5174/native-admin.html if needed, review UX screen by screen with operator. Separate concrete UI changes from existing tool-blocked N3/IPO and BLE discovery UI tasks; do not retry or bypass blocked actions. Do not reopen stability sprint without a new observed problem.

- Bounded read-only Shelly inventory at closeout (logical channel, script IDs/flags, device energy; no addresses, script code or credentials): [{"channel": 0, "energy_wh": 30849.656, "identity_verified": true, "scripts": []}, {"channel": 1, "energy_wh": 151.0, "identity_verified": true, "scripts": []}]. Incomplete probes are deferred; no output, script or counter changes.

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

## 2026-12-09 — Wi-Fi/BLE stability checkpoint (H1 PARTIAL)

Installed source `2e3b7ee018a760d97480bd4cb56e5610e1efeab0`, app `build/ble-frame-timestamp-20261209-v1/growbox_ml_controller.bin`, SHA256 `af1877365869a385cef50b8d83cc75654ec4b9138dab157e654b2072b3348a60`, 1801216 B, 57% partition free. Immediate rollback `d71d9691af705793dc9a7e38eaab5b076383aeef`, app `build/wifi-retry-matched-profile-20261209-v1/growbox_ml_controller.bin`, SHA256 `359c6ab24f82499477f78b6840ead82e4266ab5b324827d48e079f7b4cbe61d6`. Preserve both and the older H1 model and package. Exact model, installed eight-asset package and partition retained. Guarded app-only installation passed registered-port/chip, baseline/rollback, locked boot and asset checks. [Install](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-frame-install-20261209-v1.json).

- Wi-Fi retry pacing and diagnostics published d71d969; BLE ordinary IPO frame timestamp handling published 2e3b7ee. Focused and full host regressions, affected CrowPanel profile builds, normal publication gates passed. One genuinely observed preceding sample may be selected at an earlier frame timestamp, with its actual age; strict LampSafety reads and 30 s freshness gate unchanged. Rejected packets do not refresh age. No new control authority.
- Wi-Fi-only image: 60/60 direct and bridge status, ping, CO2; TP357 52/60, Xiaomi 58/60; Shelly 6/6. [Receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-wifi-retry-postinstall-continuity-20261209-v1.json).
- BLE image first five-minute window: all five climate signals fresh 60/60, ping and both status paths 60/60, one bridge Shelly HTTP 502 (5/6 valid). Separate paired read-only Shelly observations: 24/24 valid on each path, 24/24 status, max 135 ms; error not reproduced. [Climate receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-frame-postinstall-continuity-20261209-v1.json), [Shelly receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-shelly-readback-isolation-20261209-v1.json).
- Extended 919.08 s integrated observation on same boot `00000000b8648eca`: 180/180 router and ESP ping, direct and loopback HTTP 200; Shelly 36/36 valid schema per path, network status 36/36; CO2 180/180 fresh, TP357 171/180, Xiaomi 178/180; max fresh ages 29019, 27776 and 4350 ms for TP357, Xiaomi and CO2 respectively. Max status response direct 188 ms, bridge 123 ms. Locked supervisor/ML Shadow throughout. Verdict CONTINUITY_NOT_QUALIFIED; no restart observed. [Extended receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-integrated-continuity-20261209-v1.json).
- Diagnosis: HTTP/LAN and CO2 remained available in sampled intervals; BLE receive gaps or selection failures persist, and short-run improvement does not prove causation. Shelly API schema availability is not physical meter or relay acknowledgement. The original outage mechanism and 502 are not established. Do not mask failures with cached fake freshness or relax safety. Passive scanner currently 60 ms interval / 30 ms window, unchanged. No blind scan tuning or repeated nominal soaks merely to erase failure.
- Next discriminating evidence: confirm TP357 proximity and battery condition (historical battery 33%, not a current reading), then correlate actual target packet/accepted/rejected counters, ages, scan errors/restarts and lock drops with API gaps using existing telemetry or a bounded read-only observer. Previous USB opening coincided with reboot, so avoid treating serial observation as reset-free. No raw RF commands, real output activation, NVS fault injection or H2/H3 admission. H0 PASS / H1 PARTIAL / IPO CLOSED; retain prior deferred gates.

## Local live preview resumption — 2026-12-09

MVP layout accepted as a basis for further work. Dev-only read-only bridge CLOSED_SCOPED at d4745eac242cb88c706863dbf40f3b807d23d32c; 203/203 tests, full publication gate, actual localhost browser rendering and unchanged embedded bundle verified. See CURRENT_STATUS.md for exact receipts and NATIVE_ADMIN.md for the run command. Continue using the operator-owned server at http://localhost:5174/native-admin.html; no detached Local Agent process, no flash for UI changes. No new task until specific feedback or approved scope. Prior full physical/visual/accessibility qualification, import race HOLD and hardware admission limits remain unchanged.

## UX3 resumption — 2026-12-09

Functional screen cleanup CLOSED_SCOPED at 05a40b190dd723fd85a543168740041fd0461535. Final web gate 189/189; all six offline scenarios, 40/40 layout observations and mobile Escape/focus regression PASS; 42 synthetic screenshots captured against the exact published package. See [CURRENT_STATUS.md](CURRENT_STATUS.md) for the seven commits, evidence, retained local files and limitations. Visual acceptance remains OPEN; operator review the final local build/ux3-final-screen-review-20261209-v3 screenshots or http://localhost:5174/native-admin.html (verify the preview source before acceptance, do not stop the operator's process). No more routine UX tasks, passing-test repetition, speculative refactor or deployment without new feedback/scope. Keep the prior hardware boundaries and installed source; no waiver of H1, H2/H3, IPO or import race HOLD.

## Frontend cleanup resumption — 2026-12-09

Native admin/IPO cleanup CLOSED_SCOPED; source 8b71f54, maintained architecture tests 91807e9, 189/189 Vitest and normal publication gates PASS. See the latest [CURRENT_STATUS.md](CURRENT_STATUS.md) checkpoint for exact evidence, package, limitations and remaining debt, and [PROJECT_LAYOUT.md](PROJECT_LAYOUT.md) for new module ownership. Next action is operator visual review of the local preview and specific UX feedback; no additional speculative refactor, repeated passing tests, new dependencies or flash. Historical all-file lint backlog and import race HOLD are not closed by this checkpoint. Preserve installed image, hardware gates and retained local artifacts.

## UX 2.0 resumption — 2026-12-08

The operator-approved UX overhaul supersedes the earlier audit-only next action below. See the latest UX 2.0 source checkpoint in [CURRENT_STATUS.md](CURRENT_STATUS.md). All four screen layouts are published at 8e8f726; this checkpoint adds AlertDialog, maintained browser regression and evidence documentation. Visual acceptance is still OPEN. Local Vite preview uses http://localhost:5174/native-admin.html; do not stop the operator's process. Do not repeat passed tests or flash a device to obtain visual acceptance. Preserve the prior hardware boundaries and retained image/capture artifacts. Any remaining work should be specific visual feedback or a separately admitted scope.

## Handoff review — 2026-12-08

Procedure library MichalMatu/local-agent main, pinned c5fb3655e79d8637f16f72564850c612a5f52f9b; dependency order preflight, documentation-audit, architecture-audit, verification, checkpoint, handoff.

- Reviewed baseline a91000f087ee62bc68b71de93ff9bbfd7ccc056f on main, prior 32 task files matched by result files in control tree 18f80af4bbfcb0a90fe1712d9be1c8a3195aa0e5. Local preflight la-bloomml-handoff-preflight-20261208-v1 confirmed matching HEAD/remote and clean managed agent-work checkout; stopped at trailing blank line in docs/TEST_LAB.md (exit 2), before checking retained artifacts. Correct that documentation defect; verify the corrected checkpoint and retained artifact digests through a narrow read-only check, not another application test suite. No device access in preflight. Preserve both receipts.
- Scoped architecture review since 3d8a2c7: sensor drivers own timestamp validity, LampSafety owns its monotonic recovery interval, host freshness and meter tools remain in tools/ with focused tests. No new firmware owner, task, queue or physical authority. Review covers the actual recent diff, not a new whole-repository architecture certification. Further hardening of host evidence format is optional future work, not an H1 pass.
- Reused exact-source publication gates (ee20c68, ead1895, 7cb427c, 20d877d), retained failure/diagnostic and acquisition receipts documented below. Subsequent changes are documentation only. No repeated test suites, merge, deployment, ref deletion or new sprint.
- Next scope recommendation, not automatic admission: final native local HTTP panel UX audit, using current shared components/theme, responsive desktop/mobile light/dark, existing offline browser fixtures, no page-specific CSS, no layout jumps or false live status. First inventory existing evidence and prioritize demonstrated gaps; obtain operator direction before opening a new implementation scope. Physical qualifications remain deferred or open as recorded below; no network disruption, physical output, H2/H3 or IPO admission.

## H1 / TL06 scoped software closeout — 2026-12-07

Installed firmware remains ead1895ea048f66f9c02e0a33c47786b16bfd58a; subsequent main commits are host tooling/docs only. Boot 000000007a971b73 retained in live acquisition. No new firmware, reset, network change or output command.

- Freshness analyzer published 7cb427c9e6d6febbea5fd81498e56c71e6b1ccb2; 13/13 focused tests and normal pre-push gate PASS. Replayed both retained real receipts: original six API windows FAIL (six nonfresh signal observations, TP357 temperature/humidity unavailable in three windows); subsequent thirteen windows PASS_OBSERVED_SAMPLES_ONLY, not continuous qualification. TP357 gap remains OPEN, no timeout/radio policy change.
- TL06 passive status/meter acquisition published 20d877d039120035ccf8bc08b7582d88252cbab1; 10/10 focused tests and normal pre-push gate PASS. [Live receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-testlab-tl06-passive-capture-live-20261207-v1.json): three same-boot GET-only windows, 5/6 available channel observations, all five available power readings 0 W, missing first channel-1 observation explicitly null. Channel 0 output readback true, channel 1 false when available; these are remote read-only reports, not controller actuation or qualified load-role evidence. Saved locally at build/tl06-passive-capture-live-v1/capture.ndjson, 11074 B, SHA256 a59bce83b4c06565386a1a6f08d13cabe3f8e7312d037f4c4f539b1f13e1ca35. Retain the capture before build cleanup. Independent aggregate power, external clock alignment, physical feedback and ML decision quality remain unverified. Earlier 843 SD/serial comparisons remain scoped PASS; inventory found no retained real SD copy or independent meter capture in searched project-local directories.
- Scoped safe offline work and this acquisition are complete. No repeat soaks, arbitrary radio changes or synthetic data presented as measured qualification. Remaining H1 hardware fault/thermal/receiver and native NVS gates, deferred Wi-Fi matrix and visual acceptance, independent aggregate/load-role/timebase evidence and full real-data replay/ML quality remain OPEN or DEFERRED per prior operator decisions. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. No further routine task queued; resume when new evidence or an explicitly authorized next scope is available. Keep outputs locked and Rule authoritative, ML Shadow only.

## H1 safety and freshness checkpoint — 2026-12-07

Installed source `ead1895ea048f66f9c02e0a33c47786b16bfd58a`; app `build/h1-safety-sensors-v1/growbox_ml_controller.bin`, SHA256 `162582027fee98e7faf510b5a67951ec6545b4948356028174fedadc90451569`, 1799968 B, 57% partition free. Immediate rollback `ea5f7e7bf399e73335c372f0505995d6d9d11c31`, `build/h1-mvp-network-ux-evidence-v1/growbox_ml_controller.bin`, SHA256 `dde53912549b4cf8574ddba8b9d7ada6b5ec11a68c107bd5f9e4df79bdbc69a3`. Partition, model and eight-asset package unchanged. Exact build/admission and guarded installation PASS; boot_locked, ML Shadow, IPO activation closed. [Install](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-safety-sensors-install-20261207-v1.json).

- LampSafety monotonic recovery regression reproduced (premature release), then fixed; two targeted regressions PASS, published ee20c68. Existing trip/recovery thresholds unchanged. BLE and SCD41 future-dated cached sample regressions reproduced then fixed; actual host driver tests PASS, published ead1895. Both normal publication gates PASS.
- Post-install six-sample readback: inner temperature/humidity fresh 3/6, unavailable 3/6 and recovered without reboot; CO2 and both outside signals fresh 6/6. SD mounted, zero write errors/drops, locked supervisor, no ML authority. Nominal continuous freshness FAIL, not full physical qualification. [Readback](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-safety-sensors-live-readback-20261207-v1.json).
- Same-image passive USB/API diagnostic, boot 000000007a971b73: 13/13 API snapshots all five signals fresh; TP357 13 USB observations, 7 accepted additional packets, 0 rejected (59/59 lifetime), max observed age 18847 ms, reported battery 33%; Xiaomi 10 USB observations, 4 accepted/6 rejected additional packets, max observed age 15882 ms. No reset/network change. Original TP357 outage remains unresolved; short nominal observation is not continuous acceptance. No evidence for changing timeout, scan policy or sensor calibration. [Diagnostic](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-h1-tp357-gap-diagnostics-20261207-v1.json).
- Next safe work: offline Test Lab freshness-gap evidence/qualification tooling (existing sensor telemetry; preserve 30 s gate), distinguish raw receipt gaps from selection and unobserved intervals. Do not repeat nominal soaks merely to erase the failure. Physical stale/invalid stimulus, thermal trip/recovery, receiver evidence and native NVS remain open. No live fault injection, network changes, output commands, H2/H3 or IPO admission. Network MVP/TL08 previously CLOSED_SCOPED; final evidence audit done; deferred Wi-Fi backlog unchanged.

## Earlier evidence (historical installed images)

- Operator decision 2026-12-07: close Wi-Fi MVP and TL08 within proven scope; defer remaining physical qualification, no Internet interruption or host/router network changes, no further phone-dependent tests in this sprint. TL08 runner ac368a6 published, 19/19 pytest and normal publication gate PASS. Live LAN observation receipt la-bloomml-testlab-wifi-live-api-observe-20261207-v1 PASS; boot 0000000099458889, AP+STA protected, setup/available false on LAN. la-bloomml-mvp-wifi-rollback-preflight-20261207-v1 PASS: one WPA2 AP client, DHCP up, one join/assignment, zero leaves; wrong-profile POST NOT performed. Fixture inventory la-bloomml-testlab-wifi-fixture-inventory-20261207-v1 PASS: en0 carries device LAN route, en3/en4 inactive, no independent Wi-Fi candidate. Deferred backlog in TEST_LAB.md. Current installed image ea5f7e7 and rollback unchanged. Supersedes any instruction below to continue Wi-Fi trials now. Next independent task: final local-panel MVP evidence/contract audit, not another full test suite; record concrete outstanding issues and next-stage boundary. No H2/H3/IPO activation or physical actuation.
- Owner confirmed AP password and open AP work on phone. Receipt la-bloomml-mvp-ap-security-owner-confirmed-20261207-v1 exit 0: exact installed ea5f7e7, boot 000000005c2e0fc2, AP+STA, operation saved, ap_protected true, auth 3, 1 client, DHCP up, cumulative joins 2/leaves 1/assignments 2, largest internal block 31744 B. This closes the earlier owner-assisted open/protected AP gate, scoped to observed behavior; no independent bad-password control.
- USB reboot persistence receipt la-bloomml-mvp-usb-persistent-wifi-boot-20261207-v1 exit 0, finished 19:14:07Z: exact registered chip, factory image and partition verification PASS without write; boot changed 000000005c2e0fc2 -> 0000000099458889. Configured and active AP+STA, STA IP 192.168.0.19, AP IP 192.168.4.1, AP protection true and internet-time enabled all preserved, operation saved -> idle, locked HTTP runtime recovered. No flash, NVS writes, credentials or RF/relay commands. Not proof of same-boot STA reconnect, AP-only/STA-only transition, actual wrong-SSID rollback, or phone association after this reboot. These remain physical gates, not repeated software test requirements. Installed source/image and rollback in next entry unchanged.
- USB access reviewed against exact source: Stage28ServiceConsole.cpp and RuntimeWifiProvisioningTask.cpp deliberately reject legacy Wi-Fi provisioning for BLOOMML_LOCAL_HTTP. USB provides diagnostics and scoped internet-time service only; do not introduce a bypass or credentials readback merely to automate tests. Existing normal AP UI is the supported mutation path. Mac direct AP interface previously absent. Remaining mode/recovery transitions require a reachable authorized AP client and privately available known-good station credentials, with a recovery path established before AP-only/STA-only changes. No modifications to household network or access controls. H1 PARTIAL; H2/H3 NOT ADMITTED; IPO CLOSED. No further speculative coding or repeat passed tests.
- Current installed product source `ea5f7e7bf399e73335c372f0505995d6d9d11c31`; app `build/h1-mvp-network-ux-evidence-v1/growbox_ml_controller.bin`, SHA256 `dde53912549b4cf8574ddba8b9d7ada6b5ec11a68c107bd5f9e4df79bdbc69a3`, 1799936 B, 57% partition free. Eight-asset manifest `e25b8dad2b57e00fff8ae6b3041458d5e925a6fc2a27ad17a7a699383d72356d`, model and partition unchanged. Immediate rollback `c98789ecd6bc5ad99c1df285defadfc8cfce8f23`, app `build/h1-mvp-scan-ap-coexistence-v1/growbox_ml_controller.bin`, SHA256 `f38ebbfa54e3b5f5e34804a9094b25ee0ddcfcb5af147e1c3e9bb1ba0820990d`. Offline rollback admission and actual prior baseline PASS; rollback not exercised. Exact build and locked installer PASS. Receipts la-bloomml-mvp-network-ux-evidence-{exact-image,install}-20261207-v1.
- UX audit la-bloomml-mvp-network-ux-operation-layout-audit-20261207-v1 reproduced misattribution of Internet time failure and disappearance of Make open control in desktop/mobile; heading displacement was 0 px in measured outage. Narrow presentation fix, no CSS or API admission changes, conservative generic operation feedback, protected control retains last observed shape but is disabled without fresh status. Six synthetic browser configurations PASS (two extended time/recovery and four Wi-Fi flows), TypeScript/lint/build and standard pre-push quality gate PASS. First QA packaging attempt missing parent directory; corrected without repeating build. First commit stopped on ruff-format; AST equivalent, normal hooks then PASS. Receipts la-bloomml-mvp-network-ux-evidence-fix-qa-20261207-v2 and la-bloomml-mvp-network-ux-evidence-publish-20261207-v2.
- Post-install boot 000000005c2e0fc2, same boot throughout, AP+STA, LAN 192.168.0.19, AP 192.168.4.1, open auth 0, DHCP up, 0 clients/joins/leaves/assignments in three diagnostic samples; 70107 B internal free, largest 31744 B. Receipt la-bloomml-mvp-network-ux-post-install-ap-evidence-20261207-v1. No fresh phone reconnection or scan timing observed; not an AP failure. Owner prior scan/phone acceptance remains valid for preceding image. Next owner-assisted gate: rejoin BloomML AP and open panel; confirm password protection privately, then recoverable AP/STA/AP+STA transitions and actual STA reconnect. No repeat broad tests; no router changes or admission bypass. Stop introducing new features, keep physical safety gates closed, record any specific visual defect rather than speculative refinements. Older entries below are historical, not current installed identity.
- Latest installed source `c98789ecd6bc5ad99c1df285defadfc8cfce8f23`; app `build/h1-mvp-scan-ap-coexistence-v1/growbox_ml_controller.bin`, SHA256 `f38ebbfa54e3b5f5e34804a9094b25ee0ddcfcb5af147e1c3e9bb1ba0820990d`, 1799968 B, 57% app partition free. Immediate rollback `bbec71899b6e5f84477f26de95c04f09de4fb830`, image SHA256 `b7e0ada31237095798e684a5a9e9d87b4e9bf7bf50a825ebe94c26f7ece67f17`. Partition, model and eight assets unchanged. Exact build and locked installer PASS. Owner scan without disconnect PASS, cumulative hardware counters joins=1, leaves=0, assigned=1 on boot 0000000039c755bf; per-scan timing not captured. See [scan qualification checkpoint](https://github.com/MichalMatu/bloomml/blob/a037184109509feb39348c18950fd0175befbcf3/.agent/handoffs/BLOOMML_2026-12-07_SCAN_AP_QUALIFICATION_CHECKPOINT.md). Latest read-only network state confirms open AP+STA; LAN scan GET rejected 403 as designed. Receipt la-bloomml-mvp-current-network-state-20261207-v1 exit 1 due to expected 403 after valid status read; not firmware failure. No credentials or SSIDs logged. Older source and boot in following entries are historical.
- Installed exact source `bbec71899b6e5f84477f26de95c04f09de4fb830`; app `build/h1-mvp-wifi-r3-v1/growbox_ml_controller.bin`, SHA256 `b7e0ada31237095798e684a5a9e9d87b4e9bf7bf50a825ebe94c26f7ece67f17`, 1799200 B, 57% partition free. Eight-asset manifest `9fab866a4ba1c6592ae16d39c7f13e025fc059ed184559835be59fd2ed400799`, unchanged model. Rollback `6991ae830380dc0f02f49b1ac17d3f39107f894c`, `build/h1-mvp-internet-time-local-service-v1/growbox_ml_controller.bin`, SHA256 `dd93beeb60f767aa354aa6b06938af51f0243db671bf5b6e9384ba5c7c97cefb`. Partition SHA256 `4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e`. Offline rollback admission and actual prior baseline verified; rollback not exercised. Exact build and install receipts la-bloomml-mvp-wifi-r3-{exact-image,install}-20261207-v1 PASS.
- R1/R2 commit 400509d restores saved credentials/mode with fresh readiness; scan restoration compiled. R3 commit bbec718 distinguishes confirmed candidate, rejected/known prior and indeterminate persistence. Read-only verification bounded to three attempts; terminal uncertainty holds Wi-Fi service and SNTP, with no rewrite, no automatic open AP fallback. 6/6 reproduced legacy failures; 27/27 focused regression cases, active assertions, decision negative control, three actual target TUs and normal repository pre-push gate PASS. Not a physical fault-injection result.
- Nominal live AP+STA boot 00000000760e8273, LAN 192.168.0.19, AP 192.168.4.1, RTC valid. 18 tasks in two complete UART captures; third task line interleaved, summary script KeyError, not firmware failure. 70011 B internal free, 66475 B minimum, 31744 B largest, 7996024 B minimum PSRAM, 0/260 overruns, 374246 us max loop. Main and HTTP stacks warning; retain sizes. No stress claim. See [installed checkpoint](https://github.com/MichalMatu/bloomml/blob/1f4b52a5c4d160c9453b1bd2ffee3c4aae69212a/.agent/handoffs/BLOOMML_2026-12-07_WIFI_R3_INSTALLED_CHECKPOINT.md).
- Preceding exact image 6991ae8: RTC retention scoped PASS after durable OFF and operator-confirmed USB removal (host elapsed 2143.570 s, RTC 2143 s, no NTP write), re-enable PASS, natural hourly SNTP 3600 s same boot/generation PASS. Receipts la-bloomml-mvp-rtc-retention-post-off-owner-confirmed-20261207-v1, la-bloomml-mvp-internet-time-local-service-reenable-sntp-20261207-v1, la-bloomml-mvp-sntp-hourly-observation-20261207-v1. No need to repeat absent regression. Unpowered interval/battery voltage not independently measured. Actual STA reconnect/new generation remains open.
- Prior AP association/DHCP gate completed; current scan continuity checkpoint below supersedes older boot and image identity. Mac direct AP interface absent. Password protection and full AP/STA/AP+STA transitions/reconnect require normal AP UI and privately available known-good credentials; keep existing connectivity until recovery is established. No LAN POST bypass, no shared network changes. Continue independent offline UX review; no repeated passed tests.
- H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED; Rule authoritative, ML Shadow only, outputs locked. Native NVS and N3 HOLD, no bypass. TL06 scoped, full replay/meter alignment open; TL07 inference only. Preserve previous physical acceptance boundaries and standing FAST FLOW.

## Isolated local RF installation path — 2026-12-07

Operator explicitly approved variant 1: retain current RF maintenance functionality and introduce a supported, guarded laboratory installation path. Ordinary RF profile flash/flash-monitor remain prohibited. The new `scripts/stage27c_crowpanel.sh rf-lab-install` is restricted to the registered isolated CrowPanel, existing exact-image acceptance environment, explicit RF lab approval, locked local HTTP + RF maintenance profile and verified target identity. It checks clean remote source, exact candidate and distinct rollback digests, factory partition identity, locked profile metadata, model equality, embedded assets, exclusive serial access and actual installed rollback image. It writes the factory application only; no bootloader/partition/NVS erase or write, no new RF grant, no relay or configuration command. Candidate readback, new boot, locked supervisor, ML Shadow, actual live assets and denied unarmed socket route are mandatory. Candidate failure requires verified rollback; rollback failure is terminal and isolation must remain. Actual target transport and rollback behavior remain unqualified until observed on hardware. No additional product feature change.

Software receipts: la-bloomml-rf-deployment-offline-admission-20261207-v1 (15 tests and exact offline candidate/rollback admission PASS), la-bloomml-rf-deployment-transaction-host-20261207-v1 (8 tests PASS), la-bloomml-rf-deployment-adapter-negative-review-20261207-v1 (16 adapter/shell tests PASS). Additional distinct-image rejection is checked before publication. No device contact in these tasks. The previous integrated Internet time image at source 6b04d02c9a0099acb76bde26d4a017f66ace7256, SHA256 dd250d52718e2ca6f469f5b92b9900e64c8c7064b14aebb6461fb9246f24ba76, remains preserved but must not be installed as the new exact-source candidate after the installer source commit. Rebuild exact clean published source with the same tested assets and locked profile, verify rollback and target before any installation. Existing last installed 217a905e remains. Historical build-only prohibition applies to ordinary RF flash; only the newly approved explicit lab entry may be used. No bypass of tool restrictions, N3/native NVS blocks, no router outage. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.

## Physical service Internet time control — 2026-12-07

Installed Internet time firmware e9e740b passed guarded RF lab installation and live asset/locked-state checks. Owner requested disabling via API; normal LAN POST returned 403 as designed, no directly connected AP interface, no network changes or HTTP admission bypass. New narrow UART service commands `wifi internet_time status|on|off` reuse the existing Wi-Fi owner and exact setting decoder in local HTTP builds only, with explicit known locked outputs, existing AP readiness and queued durable save semantics; no new HTTP permission or direct NVS access. Focused host suite and actual ESP32 service-console translation-unit compile PASS, receipt la-bloomml-mvp-internet-time-local-service-console-20261207-v1. No device contact in that task. Publish, qualify exact-source image and use supported RF installer with currently installed e9e740b image as rollback before invoking UART. Read back OFF before physical power-cycle request. Router remains on.

## Internet time preference — 2026-12-07

Owner requested a permanent automatic Internet time setting instead of interrupting household connectivity. Network / Internet time: default enabled on missing record; persistent independent versioned Wi-Fi-owner record; invalid/unreadable record defaults disabled, no automatic rewrite. Existing setup AP admission and exact same-origin config POST remain required. STA/LAN readback only. No Wi-Fi reassociation or output authority added. On accepted configuration operation, new RTC samples are not admitted; the existing RTC owner completes any admitted correction before the Wi-Fi owner stops SNTP, clears pending/candidate samples and attempts durable write/readback. Failed save retains the previous runtime preference. RTC remains clock source; SDK hourly cadence and existing correction policy unchanged. No new task, heap allocation or blocking I/O added to the control tick.

Scoped software evidence: la-bloomml-mvp-sntp-toggle-contract-ui-20261207-v1 (10 Vitest, TypeScript, ESLint PASS); la-bloomml-mvp-sntp-toggle-backend-20261207-v1 (3 targeted host suites PASS including simulated NVS); la-bloomml-mvp-sntp-toggle-focused-integration-20261207-v1 (desktop/mobile synthetic browser confirmation/failure/read-only LAN and 4 actual ESP32 translation units compile PASS). Tested asset manifest SHA256 9fab866a4ba1c6592ae16d39c7f13e025fc059ed184559835be59fd2ed400799. Retained exact synthetic browser regression: from repository root run `.venv/bin/python tools/check_native_admin_internet_time.py <packaged-assets-dir>`. It allows only exact simulated internet_time POSTs to bloomml.invalid; no live device contact. No claim of actual SDK lifecycle, physical NVS or real hardware acceptance.

Battery retention attempt: owner-confirmed USB power removal, changed boot ID, RTC valid but successful SNTP RTC write in new boot; retention INCONCLUSIVE. Receipts and limits in agent-control:.agent/handoffs/BLOOMML_2026-12-07_RTC_RETENTION_ATTEMPT.md. Do not disconnect the household router. After exact image qualification and supported deployment, owner disables Internet time from setup AP, verifies saved OFF, then power-cycles USB and verifies OFF, valid RTC, new boot ID, no successful NTP write, and independent UTC comparison. Re-enable afterwards and observe actual SNTP lifecycle. Current installed image unchanged; full image build and authorized supported deployment still pending. No bypass of RF build-only guard, native NVS historical block or N3.

H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. Rule authoritative, ML Shadow only, output locks unchanged.

## Overnight software checkpoint — 2026-12-07

**SOFTWARE CLOSED_SCOPED / N3 HOLD (tool block). H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.** This section supersedes earlier source-state statements; installed hardware evidence below remains historical and unchanged.

Exact qualified software source (before documentation-only closeout): `3f51acc1ce57f3935e970e1ab45ff8cc5df70759`. Native-admin packaged asset manifest SHA256: `4d530b8f30202072c8e90c06bb272587b27f114373c2becd8cc1443a693ac8bb`. Combined current-bundle offline browser runner: IPO 2/2, Inventory 2/2 including malformed HTTP status and recovery, layout 16/16, Network scan disconnect/recovery 2/2. All intercepted requests GET-only, no live device contact or activation. See receipt `la-bloomml-overnight-n6-integrated-closeout-20261207-v1`. This is not a full visual or hardware qualification. No new firmware image deployed.

| Slice | Published source | Verified result / receipt on agent-control |
|---|---|---|
| N1.1 | e85339e9891c50317680fe9b5a6f2960b51d36f7 | IPO desktop/mobile PASS; la-bloomml-overnight-n1-ipo-browser-regression-20261206-v1 |
| N1.2 | 4a0b98e87a451ebe3c632c6f13b5f42a6c4d797e | Inventory 2/2, layout 16/16, IPO 2/2 PASS; la-bloomml-overnight-n1-inventory-layout-regression-20261206-v1 |
| N2.1 | 4cdab5f02436640cb6c7abcc56442a30e8fbb90e | 14 RED cases, 38 Vitest GREEN, inventory and layout PASS; la-bloomml-overnight-n2-status-wire-guard-20261206-v1 |
| N3 | HOLD | asynchronous IPO import ordering finding, no implementation/test result; tool denied task submission; blocker .agent/handoffs/BLOOMML_2026-12-06_N3_BLOCKER.md at adf331d528f02264eba6dbbbf0cb5938802e094d. Do not retry or bypass. |
| N4.1 | 7280a80d149c5e3944c49dbffc8673d79f5ee0bd | 2 RED, 12 Vitest GREEN, build PASS; la-bloomml-overnight-n4-network-evidence-20261206-v1 |
| N5.1 | e71f7e55466310833b60b63c9d1eb008de5a6e45 | 4 RED, 18 pytest GREEN; la-bloomml-overnight-n5-replay-json-integrity-20261207-v1 |
| N4.2 | 3f51acc1ce57f3935e970e1ab45ff8cc5df70759 | stale scan RED, desktop/mobile GREEN; la-bloomml-overnight-n4-scan-disconnect-20261207-v1 |

All six implementation commits passed ordinary precommit and mandatory pre-push quality gates. 21 demonstrated negative cases corrected (14 + 2 + 4 + 1), plus maintained browser regressions. N2 guards the presentation subset, not a full commissioning-envelope validator. Existing Shelly decoder rejects malformed fresh observations and invalid channel indices, and suppresses unavailable values. SNTP policy already has host boundary tests; no new SDK lifecycle or physical SNTP evidence obtained. Existing Test Lab host/fake coverage was retained; no new complete real-data replay or meter correlation claimed.

Installed source remains 217a905e4f5b6353a1874a2b76476dccfecfdb97, app SHA256 73dff13b7e9d3f96c97bfbd57a894935a3c0f5beb8839bbab2c36b010918679b, partition 4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e, installed asset manifest a869f28bc2faf44d421af0fe6d3268087a9e4f5fa3c2740501567f43a8cb0043. Preserve rollback images 438c5e9c676b6c3e1bba8cb9dfee7a46026a51a4f209d416c4b85e2a26d10846 and 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5. No physical access during overnight work; prior installed-image record, not a new on-device observation. Rule authoritative, ML Shadow only, LampSafety and OutputSupervisor unchanged, no IPO apply.

Next operator-present priorities: resolve N3 tool restriction through normal supported authorization if available, actual phone AP association/DHCP and visual acceptance, exact-source candidate integration/rollback verification before any separately authorized deployment, battery powered-off retention, real SNTP reconnect/hourly behavior, physical receiver/load/button/fault/NVS gates. No physical work unattended. No repeating green tests solely to fill time. M01–M06 CLOSED_SCOPED unchanged.

## Active H1 continuation — 2026-12-06

### Functional MVP browser qualification — offline IPO, inventory and responsive layout PASS (2026-12-06 22:04 UTC)

No product-code change since qualified installed source 217a905e4f5b6353a1874a2b76476dccfecfdb97; main 54e8a329d36dc5f17b6a0549a055f648147c3e4f is the prior documentation-only checkpoint. Exact installed image and rollback remain as recorded immediately below. All three audits used verified packaged assets (manifest SHA256 a869f28bc2faf44d421af0fe6d3268087a9e4f5fa3c2740501567f43a8cb0043), isolated browser origin and intercepted requests, without device contact.

- la-bloomml-mvp-offline-ipo-draft-browser-audit-20261206-v2: PASS, 5.672 s, desktop/mobile. Edit, navigation retention, JSON export/import, reset Mint, malformed import rejection. Default draft 7 devices, 6 signal roles, 3 logical outputs, 5 links. Only intercepted initial status GET; no live profile validation/apply. v1 did not start because task budget was insufficient; v2 corrected budget only.
- la-bloomml-mvp-offline-device-inventory-browser-audit-20261206-v1: PASS, 17.548 s, desktop/mobile with synthetic fixtures: two Shelly channels, three output observations, partial meter failure, full disconnect, recovery, no inference of physical state from command history.
- la-bloomml-mvp-responsive-layout-audit-20261206-v1: PASS, 5.873 s, 16 cases (Dashboard, Sockets, IPO, Network x 1280/390 px x light/dark). Document scroll width matched viewport width and no tested control/title/dt/dd bounding box exceeded viewport or card bounds (2 px tolerance). No page errors or unexpected requests. This is measured layout evidence, not a full visual or accessibility acceptance.

No material regression found in tested scenarios; no additional CSS, build, flash or broad retest justified. Next operator-assisted gate: actual phone AP association/DHCP and read-only panel access, with separate LAN visual acceptance. Use existing AP SSID as displayed on device; no credential disclosure or changes, no network configuration writes, no output/RF commands. If operator reports failure, preserve diagnostics and investigate the specific failure without repeated flash. Battery retention, SNTP hourly/reconnect behavior and physical receiver/load/button acceptance remain separate open gates. H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. Rule authoritative, ML Shadow only, outputs locked unattended. Do not retry blocked IPO HTTP task. Standing FAST FLOW authorization remains in effect; do not treat these offline tests as hardware sign-off.

### Installed local clock status — scoped hardware and live browser PASS (2026-12-06 21:42 UTC)

Exact source 217a905e4f5b6353a1874a2b76476dccfecfdb97, installed app build/h1-mvp-local-clock-status-v1/growbox_ml_controller.bin SHA256 73dff13b7e9d3f96c97bfbd57a894935a3c0f5beb8839bbab2c36b010918679b, 1794496 bytes (+768), 57% partition free. Partition SHA256 4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e unchanged, asset manifest a869f28bc2faf44d421af0fe6d3268087a9e4f5fa3c2740501567f43a8cb0043. Model unchanged. Previous exact installed image e83c52ba06f2d4bf44deea6e25d7bb221909ca6e SHA256 438c5e9c676b6c3e1bba8cb9dfee7a46026a51a4f209d416c4b85e2a26d10846 verified on device before flash and retained as rollback; older 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5 retained. Rollback not invoked.

Scoped hardware PASS: live local_clock valid true, UTC 1796592996 -> 1796592999, last_ntp_sync_unix_s null both times; SNTP generation 1 observed, skip reason 3, no RTC write, 90 additional RTC reads, zero read errors, 7 settled host comparisons max observed skew 2.407 s including logging/transport. This is correct already-in-sync boot behavior, not battery or source authentication evidence. 8/8 live assets exact, JS 298/301/239 ms, unarmed GET 403. 91 ML Shadow calls, 0 failures, mean 681 us max 1198 us, parity 12 vectors max delta 2.38418579e-7. Zero loop overruns (max 644517 us), no observed panic, min internal 66903 B, largest 31744 B, PSRAM min 7997996 B, stack 2652 B, 6 display refreshes. Boot locks retained, no RF TX/relay writes, no automatic output authority. Existing fault latch observed, not cleared.

Live browser read-only PASS on existing Chrome 158.0.8127.108, desktop 1280x900 and mobile viewport 390x844, RTC visibly advances in Europe/Warsaw and NTP displays Niedostepne when no write this boot; no page errors or blocked requests. First attempt failed before navigation because pinned Playwright browser executable was absent; v2 reused installed Chrome without installing anything. This is a focused DOM smoke, not full visual acceptance or real phone/AP association. Invalid/missing clock cases remain host-tested only; do not inject RTC faults to repeat them. Receipts: la-bloomml-mvp-local-clock-status-integrated-build-20261206-v1, la-bloomml-mvp-local-clock-status-hardware-qualification-20261206-v1, la-bloomml-mvp-local-clock-live-browser-20261206-v1 (environment FAIL), la-bloomml-mvp-local-clock-live-browser-20261206-v2 (PASS).

Next: independent offline IPO draft and functional device-inventory completeness audit, focused implementation only where evidence identifies a gap; do not retry blocked IPO HTTP task. Phone/AP association/DHCP, battery powered-off retention, hourly/reconnect SNTP and physical receiver/load/button acceptance remain separate open gates. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED, Rule authoritative and ML Shadow only. No repeated broad qualification or reflash solely for docs. Standing FAST FLOW authorization remains in effect.

### Local clock status — software checkpoint / handoff boundary (2026-12-06)

Receipt la-bloomml-mvp-local-clock-status-host-web-20261206-v1 passed 3/3 C++ host targets (cycle, status JSON, clock evidence), 9/9 Python schema tests, 14/14 targeted Vitest tests, TypeScript, scoped ESLint, native-admin build and actual three local-profile Xtensa translation units. Optional local_clock object on existing GET /api/v1/status only in local HTTP profile, from already-captured selected RTC sample and last successful automatic NTP write UTC this boot. No extra RTC read, polling endpoint, worker, authority, persistence or custom styling. Device card shows RTC and last NTP sync in Europe/Warsaw, unavailable or invalid explicitly; a healthy RTC with no new NTP write displays no historical sync this boot. Last successful write is historical evidence, not proof of present RTC health, battery condition, or network authentication. Existing commissioning contract remains unchanged when field absent. Web candidate JS native-admin-CkqmnIit.js, Vite gzip 122.79 kB, not integrated/flashed yet. Installed image remains hardware-qualified e83c52ba06f2d4bf44deea6e25d7bb221909ca6e, SHA256 438c5e9c676b6c3e1bba8cb9dfee7a46026a51a4f209d416c4b85e2a26d10846; exact rollback retained. Previous hardware qualification PASS; do not repeat broad qualification without regression rationale. Next chat: verify final publication receipt and clean remote HEAD; build integrated updated status panel against exact committed source, then scoped locked-profile API/assets/UI qualification with verified candidate and rollback. Validate already-in-sync boot (last NTP write null is legitimate), UTC progression and invalid/missing state, preserve output locks. Battery powered-off retention, hourly/reconnect behavior and phone/AP association not qualified. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED; no physical actuation. Existing standing FAST FLOW authorization in AGENTS.md carries forward. Do not retry blocked IPO HTTP task or bypass tool restrictions. No other work queued by this checkpoint.

### Installed integrated local HTTP MVP + SNTP RTC recovery — hardware smoke PASS (2026-12-06 20:27 UTC)

Build receipt la-bloomml-mvp-rtc-recovery-integrated-build-20261206-v1 and hardware receipt la-bloomml-mvp-rtc-recovery-hardware-qualification-20261206-v1 supersede earlier installed-image and RTC-failure checkpoints. Exact clean source e83c52ba06f2d4bf44deea6e25d7bb221909ca6e; installed app build/h1-mvp-rtc-recovery-v1/growbox_ml_controller.bin SHA256 438c5e9c676b6c3e1bba8cb9dfee7a46026a51a4f209d416c4b85e2a26d10846 (1793728 bytes, 57% app partition free). Partition SHA256 4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e; asset manifest 093d11a2a99c080efcd6466eeecc7def59225c7895cd353d1619be1daa563bd2. Prior verified rollback 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5 retained; not invoked in successful qualification. RTC time writes persist independently of firmware rollback.

Actual hardware: SNTP generation 1 observation within 0.835 s of host wall time at receipt; one successful DS3231 sync/readback in 3877 us; nine initial untrusted reads, then RTC trusted throughout settled observation, 91 additional reads, zero read errors, 7 settled host comparisons max observed skew 2.339 s including logging/transport delay; monotonic RTC progression. Host comparison is not cryptographic source authentication. No battery voltage or powered-off retention test; hourly refresh/reconnect behavior not yet qualified. Candidate boot locked, no observed panic, zero loop overruns (max 643916 us), 10 soak rows, 91 ML Shadow calls zero failures mean 681 us max 1488 us; 12-vector parity max delta 2.38418579e-7; Rule authoritative. Min internal heap 66951 B, largest block 31744 B, PSRAM min 7997756 B, stack min 2396 B. SCD +20 and SD +11, no read/write errors; both BLE inputs valid in settled checks and all five IPO inputs valid at three late status snapshots. Fault latch remains set io_status=3 following boot missing inputs, intentionally not cleared. Display 6 successful refreshes. All 8 assets matched; JS three consecutive exact transfers 305/840/290 ms, LAN AP+STA persists, inventory endpoints 1/2/3, unarmed GET 403. Shelly 11 complete readouts per channel (22 total), recurring ~85 s, both 0 W, physical roles remain unknown, no relay writes. AP diagnostics 7, no client joins/DHCP assignments observed; phone/AP association not qualified. No RF TX, no physical output activation, no change of commissioning authority. H1 remains PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. Do not repeat this integrated smoke without material regression. Next scoped work: read-only local UI clock status/diagnostics and targeted tests; offline IPO work remains separate from blocked HTTP activation path. Physical battery retention, AP client acceptance, and any physical-control admission remain separate qualifications.

### Local locked-profile SNTP to DS3231 recovery — host/target compile PASS, not deployed

Receipt la-bloomml-mvp-ntp-rtc-recovery-host-compile-20261206-v1: existing Wi-Fi owner hands off one fresh generation-scoped sample to existing RTC owner, local HTTP profile only (compile-time real outputs, thermal test and remote capture disabled). Automatic invalid-RTC recovery; valid RTC correction only for 3–300 s difference, at most once per 24 h per boot after successful correction, <=2 s no write, >300 s skip; SDK SNTP poll default hourly. Unauthenticated public SNTP is not commissioning or output authority. RTC write uses 50 ms transaction timeout, at most five transactions including readback (nominal timeout sum 250 ms, actual cycle timing to be measured). Readback must be valid and within 1 s of requested UTC; failed synchronization latches clock untrusted in RAM until a subsequent successful write/verified sample; not a persistent power-loss guarantee. Existing explicit manual write path remains. Host policy test PASS, actual three Xtensa translation units compile PASS. Receipt la-bloomml-mvp-rtc-recovery-fake-i2c-host-20261206-v1: real driver and codec against fake I2C, success with OSF set/clear, five injected individual transaction failures, wrong time readback, uncleared OSF, failed-sync latch and subsequent recovery, manual write compatibility all PASS. No device access or flash. Next: integrated image build and bounded locked hardware qualification with independent host UTC comparison, observation of RTC trust and loop budget, retain verified rollback. Battery condition and long-term retention unconfirmed; current installed image remains older rollback. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.

### Local HTTP SNTP observation — host and target compile PASS, not deployed

Receipt la-bloomml-mvp-ntp-sdk-integration-preflight-20261206-v2 verified actual ESP-IDF esp_netif SNTP APIs, one configured server, default update interval 3600000 ms. Receipts la-bloomml-mvp-ntp-evidence-policy-host-20261206-v1 and la-bloomml-mvp-ntp-observer-compile-20261206-v1: fixed-size NetworkClockSample validation (UTC range 2020–2099, current STA generation, maximum age 10 s, elapsed-time adjustment and overflow rejection) host test PASS; RuntimeWifiProvisioningTask starts SDK SNTP observation on committed ready STA, deinitializes on lost readiness or configuration change, drops stale evidence; uses existing task, no sync wait, callback stores bounded sample only. Actual local-profile Xtensa translation-unit compile PASS, existing SDK pedantic warnings. SDK default SNTP changes SDK system time; this is not authenticated RTC authority. Server pool.ntp.org, one hour SDK default; external reachability, runtime timing and lifecycle not yet hardware-qualified. No RTC write, no new schedule or output authority, no flash. Do not equate plausibility/freshness checks with authentication. Before any RTC recovery, address source authorization, readback and safe schedule admission independently; preserve locked outputs, existing RTC invalidity checks and native commissioning policy. Installed image remains earlier verified rollback; battery condition unresolved. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.

### Improved Wi-Fi conditions — asset gate PASS, RTC trust gate FAIL

Operator reported improved Wi-Fi signal (router display 53, interpreted as approximately -53 dBm RSSI, not an ESP-side measured sample). Receipt la-bloomml-mvp-lan-improved-signal-comparison-20261206-v1: same-interface gateway/ESP ICMP/HTTP each 12/12, successful probe median durations 10/25.5/42.5 ms versus prior 9/320/900 ms, no firmware change. Supports environmental radio hypothesis, not proof of cause or long-term stability. Exact existing integrated candidate requalification la-bloomml-mvp-current-panel-improved-signal-qualification-20261206-v1: all eight live assets exact, first-attempt JS transfers 302/255/325 ms, device inventory and locked GET denial PASS, 91 ML calls zero inference failures, parity 12 vectors max delta 2.38418579e-7, 0 loop overruns, min internal 66799 B, PSRAM 7994288 B, stack 2692 B. RTC present, 91 successful I2C reads but all untrusted, Unix time 0, input_sampled=0, late TP357 stale (41191 ms). Full qualification FAILED on RTC trust, not asset transport. Exact rollback verified to build/h1-mvp-shadow-wifi-no-ps-v1 SHA256 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5, embedded source a19cbebd246d7c5fb3309372cf2bf84e73af4162; 41/41 RTC reads also untrusted after rollback. Outputs fake-locked, no observed panic/overruns. Installed assets remain earlier qualified version; current hardware health degraded, not a new H1 pass. RTC battery/oscillator-stop or invalid register contents suspected, not measured; operator considering battery check. No further flash or RTC write before establishing recovery conditions. Tracked source audit receipt la-bloomml-mvp-rtc-sync-contract-audit-20261206-v1: no NTP/SNTP references in searched project source/configuration paths; DS3231 write call site is the explicit service console RTC set command; native commissioning settimeofday is system-clock initialization using an independent local reference and does not write DS3231. Existing decoder rejects oscillator-stop and invalid time registers. Preserve this fail-closed behavior. Proposed MVP extension is bounded network-time recovery with explicit source/trust provenance and verification, reusing the existing clock owner and without output activation. Battery condition is not established; no hardware write in this checkpoint. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.

### Integrated current panel candidate — rollback verified, LAN gate OPEN

Exact clean-source candidate build/h1-mvp-current-panel-v1 (source 6b790a0f8fed32cb193e8a22cb8b429de30aee96; image SHA256 3a558dd0ff1b61bc02a0722e0ff9c65d4b10375de62a064edab294a19a42fb4d; 1787584 B; 57% partition free; asset manifest 093d11a2a99c080efcd6466eeecc7def59225c7895cd353d1619be1daa563bd2) integrated published observer and offline IPO import changes. Build PASS, but installation qualification FAILED: JS received exact bytes in attempts 1/4/5, transport timeout attempts 2/3, server send failures rc=45062, only 2 consecutive matches vs 3 required. Fonts/CSS checked before JS passed with one font retry; HTML and remaining API checks after JS not reached. Observed 101 ML calls, zero inference failures, 12-vector parity max delta 2.38418579e-7, mean 804 us, max 2945 us, non-authoritative; zero reported loop overruns (max 633453 us), no observed panic, min internal 66783 B, PSRAM min 7982656 B, stack 2692 B, sensor/RTC/SD observations continued. IO fault containment state 3 observed; not an output qualification. Shelly channel complete observations 2/5, transient failure 6, roles unverified. Receipt la-bloomml-mvp-current-panel-integrated-qualification-20261206-v1. Automatic rollback VERIFIED to build/h1-mvp-shadow-wifi-no-ps-v1 SHA256 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5 (embedded source a19cbebd246d7c5fb3309372cf2bf84e73af4162), partition digest matched, fake-locked boot, 5 soak rows, 4 display refreshes, zero reported overruns, no observed panic. Installed assets are still the earlier qualified panel. Retain installed image and avoid repeated flash solely for LAN loss. No physical commands, no activation. Initial LAN control-path diagnostic v1 stopped before probes because the global default and ESP routes use different interfaces. Follow-up v2 selects the ESP route interface's actual next hop or DHCP router and checks route equivalence before comparing. If no comparable control exists, record the limitation rather than probe an unrelated network. Receipt la-bloomml-mvp-lan-control-path-diagnostic-20261206-v2: same physical en0 interface and comparable private gateway; 12 rounds concurrent bounded probes, gateway ICMP 12/12 median successful probe duration 9 ms, ESP ICMP 11/12 median 320 ms, ESP HTTP status 10/12 median 900 ms; gateway remained reachable during ESP loss, one HTTP failure with successful ESP ICMP. Durations include subprocess/client overhead, not pure ICMP RTT. This narrows the observed issue to the ESP path relative to the gateway control, not a proven radio/driver/application root cause. No radio or network configuration change. Next: review existing ESP station event and BLE coexistence diagnostics for an evidence-driven bounded change, not repeated flash or relaxed asset gate. H1 PARTIAL; H2/H3 NOT ADMITTED.

### Offline IPO contract audit

Receipt la-bloomml-mvp-ipo-offline-contract-audit-20261206-v1: schema/browser/C++ capacities aligned (24 devices, 16 roles, 4 sources/role, 24 actuators, 16 processes, 48 links). Reference compact JSON 2780 UTF-8 bytes, depth 5, structure count 163; limits 32768/8/1024, declared graph structure bound 880. This is capacity alignment, not full semantic parity or admission. Browser-only file import checks a separate 128 KiB file limit before reading and reports read failure without changing the existing draft. Larger formatted files below that limit remain editable; compact firmware compatibility remains a separate diagnostic. No transport, persistence, runtime authority or activation. Host receipt la-bloomml-mvp-ipo-offline-file-import-host-20261206-v1: 18/18 focused tests (5 import, 13 board readiness), TypeScript and scoped ESLint PASS. Software-only; installed firmware assets unchanged.

### Installed combined HTTP + ML Shadow — Wi-Fi no-power-save checkpoint

LAN comparison after publication (receipt la-bloomml-mvp-wifi-no-powersave-lan-comparison-20261206-v1): old Rule baseline 13/21, installed Shadow/no-PS 16/21 successful GETs (status 3/6, font 5/6, Shelly API 6/6, JS 2/3). JS timeout observed after 12.151 s, successful JS 3.476/5.842 s. Meter API response does not imply fresh device measurements. The two images also differ in ML Shadow; short non-randomized comparison does not isolate a causal effect. LAN stability remains OPEN. Retain installed qualified image, do not repeat flash solely to chase network loss. UI previously had independent overlapping status/meter polling; the existing GET observation now runs sequentially, skips meter polling on status failure and invalidates failed frames without modifying output commands. Host receipt la-bloomml-mvp-local-observer-serialized-host-20261206-v1: 21/21 focused tests, TypeScript and scoped ESLint PASS. Software-only checkpoint; installed assets unchanged. Does not establish a radio fix. Next: continue independent MVP software work; integrate these assets at the next justified candidate build, not a separate flash solely for networking.

Qualified installed image: build/h1-mvp-shadow-wifi-no-ps-v1, base a19cbebd246d7c5fb3309372cf2bf84e73af4162, tracked diff SHA256 0d5cd6e0cff44e665bc7b1a5b6733429c2eac645bad127a277ea9b090786058f, app SHA256 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5, 1787472 B, 57% app partition free. Partition and previously qualified model/web assets unchanged relative to combined Shadow candidate. RuntimeWifiStation applies WIFI_PS_NONE only in local HTTP beginLocal; no new owner, task, retry policy or BLE scan change. 100 s locked observation: setting return 0 and seven radio readbacks ps=0; all eight web assets exact, three consecutive JS transfers 606/662/1786 ms, first previously failing font 82 ms, one network GET retry. Live HTTP Rule/Shadow six safe proposals finite and non-authoritative; ML 91 calls, 0 failures, mean 633 us, max 1527 us, 12-vector parity max delta 2.38418579e-7. Zero panic/overruns, loop max 633135 us; min internal 66875 B, largest 31744 B, PSRAM min 7994452 B, stack 2692 B; SCD +20, RTC +90, SD +11, display 6, five late IPO signals valid, both Shelly channels five complete readings each with transient failures, both 0 W, roles not qualified. RF boot-locked; unarmed GET 403; no TX or relay writes. No observed fault latch; no H2/H3 or activation. Short qualification PASS, not proof of long-term LAN stability or AP association/DHCP. Prior combined candidate failed live asset gate and exact rollback verified; previous Rule baseline reproduced intermittent HTTP/ICMP loss, not an ML-specific failure. Passive serial opening apparently reset device at start; do not describe that audit as reset-free. Rollback: build/h1-mvp-terminal-free-approval-v1 app SHA256 27324f923f150c1cae5d7ca891b57bf3887352281aca2fcc34e2791e4e5ae7f1. Receipts: la-bloomml-mvp-shadow-combined-install-20261206-v1; la-bloomml-mvp-shadow-rollback-lan-baseline-audit-20261206-v2; la-bloomml-mvp-wifi-loss-correlation-20261206-v1; la-bloomml-mvp-wifi-no-powersave-candidate-build-20261206-v1; la-bloomml-mvp-wifi-no-powersave-qualification-20261206-v1. Next: focused read-only LAN comparison without serial or reflash; record remaining instability honestly. Physical buttons, AP client association, receiver/load evidence, IPO HTTP validation remain open. Standing authorization per AGENTS.md; no repeated verbal approval for unchanged approved scope. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED, Rule authoritative and ML Shadow only.


### ML Shadow observer presentation checkpoint

Existing native status JSON already carries rule_safe and ml_safe. The shared Process status card now displays the six safe proposal levels separately for Rule and non-authoritative Shadow, with missing, invalid or failed inference shown as unavailable. No new UI page, style, worker, control path or status endpoint. Focused web tests 8/8, TypeScript and scoped ESLint PASS; native-admin web build PASS before publication. Receipt: la-bloomml-mvp-shadow-status-projection-host-20261206-v1. This is presentation-only; the current installed firmware is unchanged. The existing Stage13 model remains explicit opt-in and its combined current HTTP profile has not yet been built or qualified. No ML Active, IPO activation or physical authority. Next: verify current model artifact and build-only compatibility of existing locked HTTP profile with Stage13 Shadow. IPO HTTP validation remains open.


### IPO decoder resource checkpoint

Host cJSON baseline peak requested memory: 12840 B reference, 1048578 B invalid flat array. Allocation-free preflight retains 32768 B limit, depth 8 and structure 1024. Over-budget inputs allocate zero cJSON memory in host tests. Borrowing tree-owned immutable identifiers reduces the ESP compiler decoder frame from 4352 to 1984 B. Focused IPO host tests PASS (0.44 s), including duplicate identifiers and escaped labels. Receipts: la-bloomml-mvp-ipo-decoder-resource-audit-20261206-v1, la-bloomml-mvp-ipo-json-resource-guard-host-20261206-v1, la-bloomml-mvp-ipo-decoder-stack-budget-host-20261206-v1. Host allocation and static stack measurements are not live ESP qualification. HTTP validation not implemented; no flash, persistence, RF or activation. H1 PARTIAL, H2/H3 not admitted, IPO activation CLOSED.


### Current MVP checkpoint — terminal-free exact RF approval, physical test pending

Isolated combined RF maintenance profile only: on Outputs page long Back
opens RF approval, previous/next select one of six endpoint/state pairs,
short OK after matching physical-render acknowledgement requests one exact
web command. Back/Home cancel selector; default RF433-1 OFF. The selector
does not send RF. Main owner consumes one fresh selection, checks queue
drops, live listener and RF readiness, enters existing maintenance owner
if BootLocked, completes admission only after coordinator tick with same
listener generation and fresh selection. Existing 15 s exact command
grant, maintenance safety envelope and no automatic outputs retained.
No new task, registry, generic network write authority, TLS or login.
This remains a lab workflow, not product authentication. Default display
config disables selector. Existing web panel needs manual refresh to show
grant; physical button interaction and positive HTTP command not yet
qualified on hardware. Do not infer either from the build or idle smoke.
Host display runtime/observer/async and host-lab output maintenance/native
socket suites PASS. ESP-IDF build and exact installed image qualification:
build/h1-mvp-terminal-free-approval-v1, base 747ac11,
tracked diff SHA256 c3e67dbbfcf06ed2f3eda5478ec14c61dd891ac61a81829d2f254c66954abc5f,
app SHA256 27324f923f150c1cae5d7ca891b57bf3887352281aca2fcc34e2791e4e5ae7f1,
1771648 B (+2208 B), 58% free. Partition and packaged web assets unchanged.
100 s locked boot observation: no spontaneous physical approval, no TX,
no relay writes, no panic, 0 loop overruns, 20 SCD samples, 90 RTC read
delta, 11 SD records, six display refreshes, all five late IPO signals valid,
both meter channels recurring (11 and 10 good samples, one transient
channel-1 failure 6 recovered). All live assets matched, three consecutive
JS transfers 395/7933/2999 ms, locked GET and two POSTs 403.
Publication formatter diff audited: line wrapping and adjacent cstdio/cstring
include ordering only; DisplayRuntime host regression PASS (3.17 s).
Installed image remains the pre-format candidate; exact qualified patch retained.
Final free internal 70107 B, PSRAM 8011064 B. Intermittent LAN latency
remains open; no repeat flashing solely to chase it.
Rollback image build/h1-mvp-manual-control-ui-asset-transport-v1, SHA256
de8919e39583e5ab3903d29fe546a8e38b0a3b06403d2a16a7b3919e763b9da2.
Receipts: la-bloomml-h1-mvp-terminal-free-approval-selector-host-20261206-v1,
la-bloomml-h1-mvp-terminal-free-approval-integration-build-20261206-v2,
la-bloomml-h1-mvp-terminal-free-approval-install-20261206-v1.
Next: operator physical button acceptance without sending RF (choose
RF433-1 OFF, refresh browser, inspect exact enabled action, let grant
expire). Physical receiver/load evidence still open; both meters 0 W.
Continue independent draft-only IPO configuration work while awaiting
operator interaction, preserve existing owners and no activation. H1 partial,
H2/H3 not admitted, IPO activation closed. No unrelated UI polish.


### Current MVP checkpoint — local manual RF UI installed, exact grant qualified

Local Sockets reuses the shared cards and theme, projects the exact single
operator grant from the existing RF maintenance admission, and enables only
its matching action. No new owner, task, generic write authority, TLS/login
or automatic maintenance entry. The current lab workflow still requires
UART to arm one command for 15 s; this is not the final phone workflow.
Host and web contract tests, lint, typecheck, synthetic mobile browser and
firmware build passed. Exact installed candidate:
build/h1-mvp-manual-control-ui-asset-transport-v1, base 9572e0a,
tracked diff SHA256 d911cdc0dfce8f9bf5dacfc01fa48de5703b6d6fa7ecde0055d39b3453852d12,
app SHA256 de8919e39583e5ab3903d29fe546a8e38b0a3b06403d2a16a7b3919e763b9da2,
1769440 B, 58% free. Partition unchanged. Eight exact live assets including
five consecutive complete JS transfers, 410–2736 ms, passed after extending
only large static asset socket send timeout from 2 s to 5 s and adding error
logging. Previous failures included LAN loss on baseline and a truncated
correct JS prefix (67610/120495 B). Short observation does not establish
long-term Wi-Fi stability or prove the underlying radio/network cause.
100 s hardware observation: no panic, 0 loop overruns, 20 SCD samples,
90 RTC read delta, 11 SD records, six display refreshes, all five late IPO
signals valid, both meters 11/11 complete samples, no relay writes or RF TX.
Final free internal 70239 B, PSRAM 8011144 B. Locked GET and two POSTs 403.
Publication pre-commit reformatted EspLocalHttpPanel.cpp; exact staged
build diff and C++ token equivalence checked before restaging. No rebuild or
reflash is implied by formatting-only publication.
Separate exact image verification and live admission test passed boot-lock
denial, exact rf433-1 OFF grant projection, wrong-body rejection without
consuming grant, revocation and expiry, restored boot lock and LAN/meter
inventory. Two transient LAN startup failures recovered. No actionable
POST or physical transmission; positive command path and receiver/load
confirmation remain open. Both Shelly meters reported 0 W, load roles
unverified; do not infer actuator authorization.
Rollback build/h1-mvp-manual-rf-http-v2, SHA256
f3c3ef45097dff85823e3a4bf1be6a91aafe711d8c40760c5dbb44ff86d6ff1f.
Receipts: la-bloomml-h1-mvp-manual-control-contract-host-20261206-v1,
la-bloomml-h1-mvp-manual-control-ui-build-20261206-v1,
la-bloomml-h1-mvp-manual-control-ui-asset-transport-build-20261206-v1,
la-bloomml-h1-mvp-manual-control-ui-asset-transport-install-20261206-v1,
la-bloomml-h1-mvp-manual-control-ui-grant-live-20261206-v1.
Next: terminal-free explicit local operator admission using the existing
physical UI and maintenance owner; review button/menu semantics first.
Keep H1 partial, H2/H3 not admitted, IPO activation closed. Continue MVP
skeleton (manual control, IPO configuration, automation, ML Shadow) rather
than repeat completed qualifications or unrelated polish.


### Current MVP checkpoint — RF HTTP lab path installed, locked-state qualified

Explicit combined local HTTP + RF maintenance build now composes the existing
SocketApi, SocketHttpMailbox and SocketMaintenanceBridge on the existing
single maintenance tick. Three fixed RF endpoints, no generic network write
authority, no new task, no TLS/login, no automatic maintenance entry, no
Shelly actuator promotion. Laboratory console may arm one exact endpoint/state
for 15 seconds, bound to live listener admission; HTTP cannot arm it. This is
not product authentication or a finished phone workflow. Operator-admitted
positive native HTTP command path has not yet been hardware-qualified.
RF TX completion is not independent physical receiver confirmation.
Socket response buffer and inventory (20840 B) verified in PSRAM, synchronization
metadata internal. Existing HTTPS adapter retains separate response storage.
Host suites output_maintenance_control_tests and native_socket_api_tests PASS.
Build-only v3 succeeded; first install failed on connection reset during
denied POST and exact rollback verified. v4 bounded body-read fix retains
initial grant check before and after read. Corrected exact candidate installed
and verified in install v2:
build/h1-mvp-manual-rf-http-v2, base c8df4b5,
tracked diff SHA256 067702dac310e1e70fc32e73fff26e9c55d4a901be14587944251adf101018bf,
app SHA256 f3c3ef45097dff85823e3a4bf1be6a91aafe711d8c40760c5dbb44ff86d6ff1f,
1767984 B, 58% free. Partition unchanged. 45 s smoke: no panic, 0 loop
overruns, RF boot locked, no transmission or relay writes, both meters
readable, all five IPO inputs valid by late status, SD/e-ink operational.
Free internal heap 69975 B, PSRAM 8010756 B. AP+STA and exact live web assets
verified, inventory endpoints 1/2/3. GET and two denied POSTs returned 403.
Publication pre-commit reformatted seven C++ files; token equivalence
against the exact tested source was checked before re-staging. No rebuild or
reflash is implied by formatting-only publication.
Network GET needed two retries (TimeoutError, URLError); intermittent HTTP
transport issue is still open, not a long soak claim.
Rollback: build/h1-mvp-local-device-panel-v1, app SHA256
8a98bed15058621313a65f4ae04b0d4672ebeb70e5ae334874a93aca0f2b990e.
Receipts: la-bloomml-h1-mvp-manual-rf-service-host-20261206-v1,
la-bloomml-h1-mvp-manual-rf-memory-admission-host-20261206-v1,
la-bloomml-h1-mvp-manual-rf-http-build-20261206-v4,
la-bloomml-h1-mvp-manual-rf-http-install-20261206-v2.
Next: qualify explicit grant and positive native route through existing owner,
including exact wrong-body/replay/expiry negative controls, without expanding
physical tests beyond known safe roles. Then design usable local phone
manual-control UX with explicit physical operator admission; preserve shared
theme, do not require HTTPS or permanent USB terminal. Shelly load identities
still unverified; meter read-only config is not write authority. Keep H1
partial, H2/H3 not admitted and IPO activation closed. No unrelated polish.



### Current MVP checkpoint — local device inventory installed

Local HTTP Sockets tab reuses the existing meter and output status projections,
shared cards and existing polling; no new firmware owner, task or API write.
Both Shelly and configured RF endpoints 1/2/3 are visible. Command history
remains distinct from independent physical feedback. Dashboard/Sockets
navigation retains the observer loop; HTTPS historical path is unchanged.
Manual switching remains unavailable in local HTTP.
11 focused web tests, lint, typecheck, synthetic mobile browser and ESP-IDF
build passed. Exact installed candidate build/h1-mvp-local-device-panel-v1,
base 93ad466, tracked diff SHA256
96b969bba04dd0291df4d7464d731925d84220f7230c5a98b1fb22e0c15d6aa3,
app SHA256 8a98bed15058621313a65f4ae04b0d4672ebeb70e5ae334874a93aca0f2b990e.
1745056 B (+160 B), 58% partition free. Verified exact flash and unchanged
partition. 45 s smoke: no panic/overruns, RF boot locked, no transmission
or relay writes, both meters readable, all five IPO inputs valid by late
status, SD/e-ink operational. Final free internal heap 70699 B,
PSRAM 8031612 B. One network GET timeout recovered on retry; underlying
intermittent HTTP timeout is not resolved. All live assets matched, mobile
Sockets and Dashboard browser smoke passed. No full soak claimed.
Rollback: build/h1-mvp-meter-panel-v1, app SHA256
4745c906d06dc0fb0ed37d3f9093fc7f6fe86ec10ae09a95cd3c2e87d98ec2a0.
Receipts: la-bloomml-h1-mvp-local-device-panel-build-20261206-v2,
la-bloomml-h1-mvp-local-device-panel-firmware-20261206-v1,
la-bloomml-h1-mvp-local-device-panel-install-20261206-v1.
Next: assess minimal typed manual request integration through existing
SocketApi, SocketHttpMailbox, SocketMaintenanceBridge and maintenance owner.
Do not add raw HTTP proxy, duplicate owner, unauthenticated physical writes
or automatic maintenance entry. Separate local HTTP read access from explicit
bounded operator-present admission. Shelly actuator roles remain unverified;
read-only target config is not actuation admission. Host-test first; keep
H1 partial, H2/H3 not admitted and IPO activation closed. Continue the
MVP skeleton rather than adding unrelated UI polish.



### Current MVP checkpoint — Shelly dashboard installed

The local HTTP dashboard presents both meter channels with relay readback,
power, voltage, current, energy and temperature. GET /api/v1/shelly exposes
bounded read-only observations, age and availability through the existing
listener; no private target identity or new output authority. Shared UI
cards and theme, no new CSS or worker. Missing data is distinct from zero.
Targeted C++/web tests, TypeScript, lint and combined build passed.
Installed exact candidate build/h1-mvp-meter-panel-v1, base 2e0198a,
tracked diff SHA256
879aef78918b427009013278691fe3e87ea402567f642a62b2b5364071737e7e,
app SHA256 4745c906d06dc0fb0ed37d3f9093fc7f6fe86ec10ae09a95cd3c2e87d98ec2a0.
Manifest includes three new-file hashes; 1744896 B, 58% app partition free.
Rollback: build/h1-shelly-recurring-meter-v1, app SHA256
99791b5a56106f6dcb3786fa712b5800304bcc7814071a964d814c3aadbafe30.
No reflash for publication alone. Physical qualification v1 verified
65 s runtime, 14 full meter samples and live API/assets, but browser
used the wrong CardTitle selector. Corrected offline browser passed v2,
which rolled back after an HTTP timeout. v3 exact reinstall passed
45 s runtime smoke, live AP+STA, all assets, fresh API cycles (7/6 valid
samples), and actual mobile dashboard. Intermittent timeout cause not
established; no long soak or complete network mode qualification claimed.
Settled free internal heap 71083 B, PSRAM 8031980 B at final soak sample,
no loop overruns/panic, RF boot locked, no RF TX or relay writes.
Receipts: la-bloomml-h1-mvp-meter-panel-build-20261206-v1,
la-bloomml-h1-mvp-meter-panel-install-20261206-v1/v2/v3.
Operator priority: complete MVP skeleton before polish. Next review the
existing device inventory and supervised maintenance request path for
local HTTP device panel, then IPO draft/configuration and climate/ML
integration. Do not expose direct raw RPC proxy or duplicate owners.
Physical meter-to-load mapping and RF receiver confirmation remain
unverified; do not assume relay role or enable automatic outputs/IPO.
H1 remains PARTIAL. H2/H3 not admitted.



### Latest H1 checkpoint — recurring Shelly measurements

Existing single read-only worker now supports explicit repeated passes;
target identities and monotonically increasing request tokens remain pinned.
Optional voltage/current/energy/temperature fields distinguish missing data
from actual zero. Existing 10 s observation lifetime remains enforced.
The 8 s nominal pass interval produced 11 full observations per channel
over 84.56/84.57 s in the 100 s hardware acceptance window.
No new worker/task, relay writes, RF transmission or automatic authority.
Candidate base 8ac9c88, tracked diff SHA256
8ea4708bf5e6c0dc2557cde44c94d6a79437c95f8d0d8d6be14fd097e2ea405e,
app SHA256 99791b5a56106f6dcb3786fa712b5800304bcc7814071a964d814c3aadbafe30.
Exact verified candidate remains installed, no reflash for publication alone.
Rollback image: build/h1-local-http-rf-maintenance-v1, app SHA256
64d3cac4f1b7b92b8a6b982d32ce970335f4ddc20aad0eb0b675fe90db088352.
Settled free internal heap 71495 B, PSRAM 8031976–8031992 B, flat
first-to-last settled samples, no overruns/panic, 20 SCD41 samples, RTC
read delta 90, 11 SD writes, 6 display refreshes. AP+STA persisted.
Both meter channels report 0 W; physical load mapping remains unknown.
Evidence: la-bloomml-h1-shelly-recurring-meter-build-20261206-v3,
la-bloomml-h1-shelly-recurring-meter-install-20261206-v1.
Four targeted host suites passed across the original and corrected fixtures.
Next: expose bounded read-only meter snapshot with explicit age/availability
through existing local HTTP architecture and shared native UI components.
Avoid new network clients, duplicate workers, private target identities in
public assets, per-page CSS or actuation endpoints. Verify stale/unavailable
rendering and cross-task snapshot ownership. No physical load qualification
or IPO activation is implied; H1 remains partial.


### Latest H1 checkpoint — RF service transport qualified

Explicit opt-in local HTTP + RF maintenance-only build reuses the existing
OutputMaintenanceControl and maintenance-only startup; normal local HTTP
remains RF locked. No HTTP output endpoint or new actuation owner. Hardware
candidate base 37cc6ad, tracked diff SHA256
03c9189f9580cf09b4b7dc186793dab3b9112245940cde234b1f86d363b5d531,
app SHA256 64d3cac4f1b7b92b8a6b982d32ce970335f4ddc20aad0eb0b675fe90db088352.
Exact candidate remains installed, no flash for publication alone.
100 s hardware test: RF ready, explicit MaintenanceLocked entry, both
Shelly read-only channels, AP+STA persisted, sensors/SD/display healthy,
no overrun or panic. Settled internal free 71615–71735 B.
Fan OFF/ON/OFF completed all three RF transport requests with tx_error=0.
Both Shelly power readings stayed 0 W; .10 relay ON and .17 relay OFF
throughout. Physical fan state and current meter-to-load topology remain
UNCONFIRMED; final OFF is command evidence only. TP357 was fresh at 20.5 C.
No Shelly relay writes, no automatic authority, no IPO activation.
Prior stable exact Shelly diagnostic image retained as rollback.
Evidence: la-bloomml-h1-local-http-rf-maintenance-build-20261206-v1,
la-bloomml-h1-local-http-rf-maintenance-install-20261206-v1,
la-bloomml-h1-rf-fan-bounded-physical-check-20261206-v2.
Do not repeat fan RF TX or expand to lamp/humidifier just to chase a zero
meter reading. Establish physical load and meter roles first. Continue
software read-only telemetry independently. H1 remains PARTIAL.


The operator authorizes controlled Shelly/RF433 hardware tests on the designated
safe lab setup without repeated approval for the same scope. Existing Rule,
LampSafety, maintenance interlocks, OutputSupervisor ownership and closed IPO
activation remain unchanged. No unrelated device switching or ML actuation.

AP+STA was verified from the home LAN and survives reboot. The installed
local HTTP diagnostic candidate (base d922980, exact app SHA256
a4d0de32fdb959a0e0e5d9ebe27ff391ae2ecdded56daa3091988a219cf0b484)
adds one explicit read-only Shelly pass using the existing worker, Wi-Fi owner
and local-only target header. Both Gen3 channels returned identity and status
with power from ESP32. No relay write or RF TX. The diagnostic is one-shot,
not a continuous meter or product Sockets UI. Target material remains local.
The image includes uncommitted changes relative to the embedded base SHA;
the hardware receipt and candidate manifest establish exact provenance.

Receipts: la-bloomml-h1-shelly-discovery-runtime-audit-20261206-v1,
la-bloomml-h1-local-http-shelly-diagnostic-build-20261206-v2,
la-bloomml-h1-local-http-shelly-diagnostic-install-20261206-v1.
Three focused host suites passed. App 1741024 B, unchanged partition table,
100 s hardware observation: 19 SCD41 samples, 90 RTC read delta, 11 SD writes,
6 display refreshes, four PSRAM placements, no loop overruns or I2C/SD errors.
Settled free internal heap 72843 B, PSRAM 8031984–8032832 B.
The one-shot worker consumes resources for its firmware lifetime; assess
its stack and bounded buffers before adding recurring observations or RF.
Retained exact rollback d922980 app SHA256
7941ac32d98d1c5bfbe9e92adc42047138d5183a5710b59693b8d6bccaa4e407.

Next: use the existing supervisor-owned maintenance path for RF433 and Shelly;
establish device roles before writes, preserve independent meter evidence,
test one controlled transition at a time and restore initial state. No
direct raw HTTP proxy, duplicate network owner, or automatic output enable.
H1 remains partial; physical thermal/fault/receiver qualification is not
implied by successful communication. H2/H3 not admitted.

The following older handoff sections are historical context where superseded.


## Resume here

- Repository MichalMatu/bloomml; source main; agent-control for task/results;
  gh-pages publication only. Read AGENTS.md and fresh daemon state before work.
- M01–M06 CLOSED_SCOPED (software host/fake); H0 historical PASS, H1 PARTIAL,
  H2/H3 NOT ADMITTED, ClosedIpoActivationGate closed, ML Shadow only.
- Installed firmware 594a703946f4376ac2b12f3fbcdf08c5c2268342, RF and normal
  physical outputs locked. Preserved image SHA256
  06517ad88035d6d2c953f503eca77b4abed51f21da41657164924413855211ca.
  Exact old rollback was not recovered; operator waived further attempts.
  Do not repeat them or claim a source rebuild is exact rollback.
- Native admin software qualified: full asset-equipped image at 98efb76
  (8 assets / 201862 bytes, 60% nominal app partition free, 97377 bytes
  linker DIRAM remainder); local sender and synthetic host mbedTLS identity
  checks at 073a575, 8/8 and 6/6 PASS. These are not physical TLS/heap evidence.
  Receipts: la-bloomml-native-boot-bootstrap-check-20261204-v2,
  la-bloomml-native-bootstrap-sender-check-20261204-v1 and
  la-bloomml-native-sdk-identity-runtime-check-20261204-v1.
- Repository readiness audit and scoped preparation: see the current
  [checkpoint](checkpoints/2026-12-05-repository-readiness.md) and terminal
  receipts. Fetch the current source SHA, not a hard-coded handoff SHA.

## Next work: physical acceptance of the local network MVP

The operator approved AP, STA and AP+STA, persistent settings, scanning and
browser setup. The previous USB-only/HTTPS commissioning plans are historical.
Use the existing HTTP profile and React/shadcn Radix Nova design system.
One Wi-Fi owner, one HTTP listener, read-only climate status, draft-only IPO.
Network configuration is admitted from the device AP, open or password-protected.
The operator explicitly removed mandatory AP protection and MAC/IP client-list admission;
retain same-origin writes and local AP destination checks. Open AP traffic is not encrypted.

First boot: read the BloomML SSID from the e-ink System page. Join
the open AP (or use the operator-set password if configured), open its
IPv4 address (normally http://192.168.4.1/), then use Network to scan or
enter an SSID and password. AP protection is optional; open AP traffic
is not encrypted. AP+STA retains the setup AP;
STA closes it after confirmed association and a result-readback window.
On station loss it restores the setup AP and retries. The saved profile
survives reboot; NVS at-rest encryption is not enabled. A working e-ink
display is required for normal first setup. The local HTTP build requires
GROWBOX_EINK_DISPLAY_ENABLED=1; do not install the earlier disabled-display
candidate from 52b2b8f. Do not copy passwords into task
logs or browser-test artifacts. No terminal is required for normal setup.

Software evidence: la-bloomml-wifi-mvp-integration-20261205-v1 and v2;
135 web tests, 24 native C++ suites, 24 Python tests, NVS fault regression,
five architecture gates and four synthetic browser configurations passed.
The native HTTP firmware linked with 63% application partition remaining.
These are not real-radio, runtime heap or physical display evidence.
Reproduce browser qualification after the web build with
.venv/bin/python tools/check_local_network_browser.py.

Use the existing stage27c flash path only with explicit
BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE=1, authorized PORT=/dev/cu.usbserial-130,
and BLOOMML_LOCAL_HTTP_IMAGE_SHA256 from an exact clean-source build receipt.
Require physical isolation, exclusive port access, no RF TX or physical
outputs. Do not use any other serial device or bypass the flash guards.
Physical acceptance: boot, read the local display, AP/browser access,
scan, valid and invalid STA association, saved-profile reboot, STA-only
and AP+STA transitions, AP recovery, wrong-interface request rejection,
BLE/SD/control timing and heap/stack evidence. Do not claim physical
acceptance from a successful flash. No IPO activation or ML Active.

## Remaining independent qualification

- [TEST_LAB.md](TEST_LAB.md): TL01–TL05 scoped PASS; TL06 SD prefix and
  843 comparisons PASS, independent meter/full replay and ML decision
  quality open; TL07 inference-only CLOSED_SCOPED (72 native numerical
  outputs; 281 live calls, no failures, mean 356 us, max 1090 us). The
  historical nominal run did not inject a physical SCD41 fault.
- [CURRENT_STATUS.md](CURRENT_STATUS.md) and [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md):
  H1 stale/invalid, thermal trip/recovery and independent receiver evidence
  remain open; native NVS fault/recovery skipped and operator-owned.
- Manual e-ink button/visual qualification remains separate.
- Keep one Rule authority, one OutputSupervisor, independent LampSafety and
  observer-only display. Transport completion is not physical acknowledgement.

## Historical evidence (not active instructions)

[Previous complete handoff at 0321a06](https://github.com/MichalMatu/bloomml/blob/0321a06862c7910e92bb26a38c04af7697bdd865/docs/NEXT_CHAT.md);
[M06 checkpoint](checkpoints/2026-12-03-bloomml-m06-software-integration.md);
[H1 SD/freshness](checkpoints/2026-12-03-bloomml-h1-sd-freshness.md);
[Shelly checkpoint](checkpoints/2026-12-03-shelly-transport-integration.md).
Historical firmware IDs and older plans are not current installation state.

## Local HTTP AP security revision (2026-12-05)

Operator requested open AP by default and optional user-chosen WPA2 password.
The isolated HTTP observer build retains physical output/RF locks. The new
setup_v2 record intentionally supersedes generated setup_v1 credentials once,
without erasing the station profile or other NVS. A corrupt/unavailable v2
record does not silently downgrade to open. Only associated AP clients may
change AP security; open AP is unauthenticated and HTTP is not encrypted.
An AP password is optional; using it before sending home Wi-Fi credentials is recommended, not required.
The System display shows AP password state, not the secret. No change to TLS,
output authority, IPO, or other firmware profiles. Hardware acceptance pending.

### Local AP client association investigation

The operator reported that the installed open AP is visible but phone connection fails.
A 65-second serial observation recorded zero joins/leaves/DHCP assignments and
16,448–20,704 bytes free internal memory. This is a lead, not a confirmed
cause. The isolated local HTTP profile reduces static RX buffers from 16 to 8,
limits dynamic RX to 16 and uses RX BA window 6, with explicit 100 ms beacon
and open/WPA2-compatible defaults. No change to BLE, display or output safety.
The Wi-Fi owner reports bounded numeric AP auth, channel, association/DHCP
counters and internal heap/largest block every 15 seconds; no SSID, MAC, IP
or credentials in these diagnostics. Physical phone acceptance remains open.
