# BloomML — aktualny stan

**Q1 tooling/lab implementation complete locally; exact-source publication acceptance requires a terminal unskipped quality receipt.** See [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md) and [NEXT_CHAT.md](NEXT_CHAT.md). Product behavior, qualification and physical gates are frozen. Q1 completion is not yet established.

**2026-12-12 — C3d offline execution CLOSED_SCOPED / QUALIFICATION HOLD.** C2 published at main@769c7c772cf52dc13039783bc8d48a6b8d6d2764. C3a–C3c research retained; C3d 216/216 DEV episodes, 33/33 focused tests, host scalar FP32 parity PASS; none of three candidates passes all DEV gates. Targeted intermediate duty, objective and cadence experiments did not resolve the joint energy/tracking/switching criteria. T-only stays locked without RH; no FINAL, hardware or UX changes. See [C3d closeout](simulator/C3D_OFFLINE_QUALIFICATION.md). Research published at [a517cbf8](https://github.com/MichalMatu/bloomml/commit/a517cbf8c765eae1e8864bd734c43a3f1be1b60e); exact publication and frontend gates PASS. Rule authoritative, ML Shadow.

**Historical 2026-12-11 — C2 CLOSED_SCOPED (subsequently published).** See [C2 checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md). Neutral compiler and legacy migration qualified with 8192 matrix cases, 81 host + 9 display/Clay, 92 Python, architecture and CrowPanel build PASS. Exact Mint admission, active runtime, required-sensor Safety, Rule/Shadow authority and 78 local UX paths unchanged. No C3 started.

**2026-12-11 — C0/C1 CLOSED_SCOPED.** Coordinator accepted C1 offline qualification. See [C1 checkpoint](checkpoints/2026-12-11-bloomml-c1-subset-qualification.md), [NEXT_CHAT.md](NEXT_CHAT.md) and [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md). Legacy model 44/6, Rule authority, Shadow only, required-sensor Safety and closed physical admission unchanged. T-only without RH remains intent-only under the current Safety gate; optional-goal ML and adaptation not qualified. Prior UX source and UX checkpoint remain local and unpublished; no firmware deployment. Publication evidence is recorded in the terminal agent-control task result, not inferred from the prior focused regressions.

**2026-12-10 · źródło: `MichalMatu/bloomml` / `main`**

**STATUS: H0 PASS / H1 PARTIAL / IPO ACTIVATION CLOSED.**

## 2026-12-11 — active ML-first backend convergence

[ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) and PROJECT_ROADMAP define target and work order. One adaptive ML-primary controller: available Inside/Outside measurements, selected targets, equipment functions. Joint optimization of feasible goals, no manually wired climate processes, no mandatory full inventory. Automatic installation-specific learning and validated persistent state on ESP32. Rule fallback; independent Safety and OutputSupervisor. Offline Kaggle training. Current Rule/Shadow authority and hardware gates unchanged until qualified. Local UX preserved and paused, 249/249 frontend, 32/32 layouts PASS; subsequent engine-table 29/29 focused PASS only. Unpublished; no deployed change. Kaggle current access/quota/GPU not reverified. C1 and C2 closed scoped; C3d execution closed scoped with qualification HOLD. Further ML research requires separate coordinator assignment. No hardware contact in C0-C3.

## 2026-12-10 — historical stabilization closeout (not work order)

Operator ends active stabilization sprint and resumes UX and ordinary read-only use. Retain installed 90% BLE candidate `1359eea23b5cdde5771f837d5aa490ce40cc0b9b` (exact image and rollback below). No more radio tuning, repeated qualification or new firmware installation without a material defect. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED; outputs remain locked, Rule authoritative and ML Shadow only. This is scoped sprint closure, not hardware acceptance or permission to operate actuators.

- Xiaomi BTHome advertisements may carry separate objects; metadata-only packets are expected. Current strict paired climate acceptance and actual timestamps are retained. The next investigation, only if practical symptoms recur, should evaluate independently timestamped T/RH against LampSafety and coherent-pair requirements; never refresh missing fields or merge stale values. Four boot-local unsupported objects at integrated-test end; no established continuity defect from them. Diagnostic capture deferred rather than expanding this sprint.
- Shelly integrated readback: channel 0 37/37 on each path; channel 1 23/37 direct and 27/37 bridge. Paired audit: 23 both available, 10 both unavailable, four recovered between direct/bridge reads. Nominal eight-second sequential pass period and ten-second measurement lifetime do not prove root cause. Other projects may have installed scripts; do not modify those scripts, counters, network settings or outputs. No blanket fix or claim of full availability.
- Energy counter is device-reported accumulated active energy in Wh, not consumption since BloomML started. 30849.656 Wh = 30.849656 kWh. Backend already reads `aenergy.total` without scaling. Presentation-only correction: show accumulated energy in kWh with Polish formatting, retaining raw API Wh and missing/zero semantics. No energy reset. No new firmware image or embedded asset deployment as part of this closeout.
- Historical resume instruction superseded 2026-12-11. Preview remains http://localhost:5174/native-admin.html. Do not retry/bypass blocked N3/IPO or BLE UI actions or reopen stabilization without new evidence.

- Bounded read-only Shelly inventory at closeout (logical channel, script IDs/flags, device energy; no addresses, script code or credentials): [{"channel": 0, "energy_wh": 30849.656, "identity_verified": true, "scripts": []}, {"channel": 1, "energy_wh": 151.0, "identity_verified": true, "scripts": []}]. Incomplete probes are deferred; no output, script or counter changes.

## 2026-12-10 — retained 90% BLE scan duty and integrated continuity checkpoint (H1 PARTIAL)

Installed source `1359eea23b5cdde5771f837d5aa490ce40cc0b9b`, app `build/ble-scan-duty90-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `2c009cd68886365de8a99d79182262e06886abd6c9054a88437d09f37633f24e`, 1805904 B, 57% partition free. Immediate rollback source `132c5cd149cbd5df69f5ec7c7f9116356d1686b1`, app `build/ble-scan-duty83-exact-20261210-v1/growbox_ml_controller.bin`, SHA256 `14572d2be6cc8c7b38839a774869e3c2705c85cdab8d04ffa0840fa9d674c352`. Exact model, partition and eight assets verified; guarded app-only installation and locked boot PASS. [Install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-install-20261210-v1.json).

- Retain 60/54 ms (nominal 90%, not measured radio airtime). The matched 600 s test: 121/121 fresh for all five signals, TP357/Xiaomi accepted deltas 185/94, boot maximum valid gaps 23.445/20.075 s, status p95 79.2 ms/max 109.1 ms, discovery max 87.6 ms, zero unsupported objects since boot at that point. CONTINUITY_OBSERVED_PASS and METADATA_CLASSIFICATION_PASS in that window. [Short receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-live-20261210-v1.json).
- Extended 1800 s on same boot 00000000d16a3cc5: 361/361 fresh all signals, ESP ping 31/31, TP357/Xiaomi accepted deltas 541/299 vs 467/265 at 83%; maximum gaps 23.445/20.075 s vs 29.784/30.083 s at 83%. Both 90% maximum gaps were already present at extended-window entry and did not increase. Status p95 73.3 ms/max 225.3 ms vs 86.0/496.7 ms at 83%; no HTTP errors or application scanner/registry drops. CONTINUITY_OBSERVED_PASS. Two unsupported Xiaomi objects accumulated between the short and extended windows, none during the extended window; METADATA_CLASSIFICATION_NOT_QUALIFIED under strict boot-local criterion. Evidence `build/ble-scan-duty90-extended-20261210-v1/observations.ndjson`, SHA256 `1e7db2fd34019638374c76e31c36257a5b74460d2c7573f2841daa8be36ce208`. [Extended receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ble-scan-duty90-extended-20261210-v1.json).
- Integrated 900 s, same boot: direct and loopback bridge status 181/181 each, all five signals fresh at all samples on both paths; network and Shelly schema 37/37 each per path, ESP ping 37/37, BLE discovery 181/181. At least one Shelly meter available at every sampled read on both paths; schema success is not physical output acknowledgement. TP357/Xiaomi accepted deltas 303/152, max gaps 23.445/24.069 s, zero TP357 rejects, Xiaomi 149 metadata-only and two unsupported rejects (four unsupported since boot). Status max direct 156.8 ms/bridge 508.5 ms, discovery max 169.2 ms. No HTTP errors or scanner/registry drops. INTEGRATED_OBSERVED_PASS. Evidence `build/ble-duty90-integrated-20261210-v1/observations.ndjson`, SHA256 `48a8b3f61ba856497cad7ba83e6825ad8f305faf0b07eecd5e3298511d129a6f`. [Integrated receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-duty90-integrated-20261210-v1.json).
- Selected 90% based on measured extended and integrated observations, not a proof of all-environment reliability. Stop scan-duty tuning absent material regression. Deferred unless practical symptoms recur: bounded target-only diagnostic capture of unsupported BTHome object IDs/payloads, preserving strict decoder acceptance and true timestamps; do not broaden decoder based on speculation. Preserve read-only discovery, Rule authority, ML Shadow, strict LampSafety, 30 s freshness, boot lock. No network reconfiguration, physical output command, UI tool-block bypass, or H2/H3 admission. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED.

- Integrated per-channel Shelly availability counts (logical channel, available): {"bridge": {"(0, True)": 37, "(1, False)": 10, "(1, True)": 27}, "direct": {"(0, True)": 37, "(1, False)": 14, "(1, True)": 23}}. No physical output acknowledgement inferred.

## Current functional status (2026-12-10)

| Area | State and evidence boundary |
| --- | --- |
| M01–M06 software | CLOSED_SCOPED; IPO graph, inputs, outputs, Rule and host/fake integration |
| CrowPanel / BLE / SCD41 | Actual measurements on locked board; retained 90% BLE; latest integrated sample window all five measurements fresh 181/181, no scanner/HTTP errors |
| RTC, SD, e-ink | Historical bounded hardware PASS for clock, SD and display refresh; battery retention, full key/visual and fault acceptance remain open |
| Local HTTP / Wi-Fi | Functional MVP and TL08 CLOSED_SCOPED; direct/bridge status and ESP ping passed; full mode/recovery matrix deferred |
| Shelly | Read-only: channel 0 37/37, channel 1 intermittent; both script inventories empty, accumulated Wh counter correct; kWh formatting published in source, not embedded deployment |
| Web UX | UX3 offline technical checks closed in scope; local read-only preview works; visual acceptance and latest asset deployment open |
| BLE discovery | Bounded read-only API implemented and measured; previously blocked UI remains deferred |
| IPO | Draft-only, fixed Mint active; N3 asynchronous import finding tool-blocked; no native apply |
| Outputs | Supervisor remains sole owner; locked unattended; physical stale/invalid, thermal and RF receiver/load qualification incomplete |
| ML/MPC | Actual bounded inference PASS in Shadow; decision quality, real-data replay/independent power alignment and safe authority not qualified |
| H0 / H1 / H2 / H3 / H4 | PASS / PARTIAL / NOT ADMITTED / NOT ADMITTED / LATER |

Priority now: C1-C3 backend convergence and ML/adaptation qualification. No repeated stabilization soaks, arbitrary radio changes, output authority, blocked-tool retries or flash without applicable admission. H1 then H2/H3 separately gated.

## Architecture and QA closeout

Repository-wide software gate at eb2b25d passed (207 web tests plus type/lint/both builds and normal pre-push gate). Two focused source-only extractions separate Wi-Fi SNTP implementation and read-only console status formatting into their own translation units; public API, single owners, locks and all moved method bodies remain unchanged. See [AUDIT_STATUS.md](AUDIT_STATUS.md) for the explicit disposition of remaining large modules and the terminal closeout receipt. No new firmware deployment, hardware qualification, output or IPO authority. Historical QA evidence; refactoring solely for line counts is not a priority.

## Historical evidence

The full previous handoff/status, including all earlier task receipts, build paths and deferred gates, is preserved at [pinned CURRENT_STATUS.md](https://github.com/MichalMatu/bloomml/blob/a8c9a168fbe123d434074b99e449663a45268bdf/docs/CURRENT_STATUS.md). Do not use superseded installed-image statements or next-action text as current instructions. See [HISTORY.md](HISTORY.md), [TEST_LAB.md](TEST_LAB.md), [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md) and [AUDIT_STATUS.md](AUDIT_STATUS.md).
