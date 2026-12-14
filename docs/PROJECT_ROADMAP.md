# BloomML — active ML-first roadmap

**Active C4 (2026-12-14):** actual thermostat slice with existing Input/Targets/Rule/ML Shadow/Safety/OutputSupervisor and SD evidence, including targeted C5/C6 observability only. Production Unlock accepted CLOSED_SCOPED. No new ML research, no ML Active, no second logger or controller; empty socket verification first, explicit owner consent before connecting/energizing loads. [CURRENT_STATUS.md](CURRENT_STATUS.md) and [NEXT_CHAT.md](NEXT_CHAT.md) govern continuation.

**Historical owner scope (2026-12-13):** Universal Output Integration, Shelly-first qualification, using existing neutral compiler, profile activation owner, Safety and OutputSupervisor. Runtime configuration must support subsets and multi-channel devices without laboratory bindings in product code. RF433 remains an alternative transport; defer physical RF campaign and optional bounded Learn ON/OFF, RX frame monitoring and diagnostic evidence until after normal output admission. A received RF frame is not physical relay confirmation or control authorization. No ML Active or load qualification in this scope.


**Historical owner-authorized slice (2026-12-13):** U1–U5 native MVP operator flow, reusing current P1/C4 runtime and native UI. Complete scoped qualification/publication and locked physical panel acceptance before new output qualification. Prior no-UX work orders below are historical for this sprint; no new C3, Q2, C5/C6, physical actuation or V3 NVS work. See [CURRENT_STATUS.md](CURRENT_STATUS.md).

**2026-12-12 — C3d offline execution CLOSED_SCOPED / QUALIFICATION HOLD.** C2 published at main@769c7c772cf52dc13039783bc8d48a6b8d6d2764. C3a–C3c research retained; C3d 216/216 DEV episodes, 33/33 focused tests, host scalar FP32 parity PASS; none of three candidates passes all DEV gates. Targeted intermediate duty, objective and cadence experiments did not resolve the joint energy/tracking/switching criteria. T-only stays locked without RH; no FINAL, hardware or UX changes. See [C3d closeout](simulator/C3D_OFFLINE_QUALIFICATION.md). Research publication verified; see [CURRENT_STATUS.md](CURRENT_STATUS.md). Rule authoritative, ML Shadow.

2026-12-11. [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) governs the product.
Q1 published and accepted in scope (PUBLISHED_SOFTWARE_GATE_PASS / Q1_PARTIAL_ENVIRONMENT_AND_METRICS). Q2 not started. P1 CLOSED_SCOPED and accepted; [terminal verification](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-p1-final-verification-20261212-v1.json). Current assigned slice C4. Evolution, not revolution (80/20): reuse existing code and evidence, close material MVP gaps, avoid new frameworks and speculative limitations. No new ML research or UX work. See [P1/C4 boundary](P1_BACKEND_INTEGRATION.md). Locked Rule/Shadow deployment is a temporary baseline, not the product goal.

Input (Inside/Outside) + enabled Targets + Output functions -> one joint adaptive
ML controller -> constraints and Rule fallback -> independent Safety ->
OutputSupervisor -> execution evidence and observations -> local learning.
Same controller for minimal, intermediate and full supported inventory.

M01-M06, local HTTP MVP, TL08, stabilization and UX3 CLOSED_SCOPED. Semantic
inputs, output equipment, Rule, graph and host/fake integration exist.
Local frontend 249/249 and layouts 32/32 PASS; later comparison 29/29 focused
PASS only. Unpublished. Existing 44/6 inference, calibration, physics/MPC,
training/export, replay and parity reusable. Prior model quality gates failed.
C0 and C1 CLOSED_SCOPED (coordinator accepted 2026-12-11). C2 CLOSED_SCOPED and published at 769c7c772cf52dc13039783bc8d48a6b8d6d2764. See [C2 checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md). Optional-goal ML quality, on-device learning and physical admission remain open.

### Reuse the already qualified subset foundations

- [M03 configurable inputs](checkpoints/2026-11-28-bloomml-m03-configurable-inputs.md):
  exact source 4fc585d3155bddb115d3c5e6a52123f791edaf8c; host coverage for
  SCD41-only, BLE-only without CO2, mixed sources, priority fallback,
  missing/invalid/stale data, ID substitution and shared clock. No physical
  alternate-profile apply.
- [M04 configurable outputs](checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md):
  all 128 subsets of seven MVP output roles; host 53/53 + 9/9 PASS,
  adapter/endpoint/lifecycle/dwell and execution truth; no physical
  admission of alternative equipment. Keep the existing equipment projection.
- [M05 multiparameter Rule](checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md):
  2560 deterministic decision cases = 64 climate equipment subsets x
  10 scenarios x 2 humidity modes x 2 light states; host 62/62 PASS,
  Python parity/runtime 13 PASS, CrowPanel build PASS. This is Rule software
  quality evidence, not ML model/adaptive quality or physical qualification.

C1 compared the actual code/test inventory to these receipts. [C1 checkpoint](checkpoints/2026-12-11-bloomml-c1-subset-qualification.md) records accepted scoped evidence and limitations. The following qualification criteria are retained for context.
Do not rerun M03-M05 simply because the product direction changed. Add only
uncovered target semantics: independently enabled temperature and humidity
goals (CO2 enable already exists), shared joint objective, T-only and T/RH
with one available role, missing/disabled goals vs sensor failures,
partial inventory and ML diagnostics/model coverage. Re-run affected
existing tests after behavior changes and normal full gate before publication.
The availability masks alone are not evidence of trained/adapted decision quality.


| Gate | Deliverable / evidence |
| --- | --- |
| C0 | CLOSED_SCOPED — unified contract, docs and direction reaudit; retain evidence |
| C1 | CLOSED_SCOPED — targeted offline optional-goal/subset tests: T-only, T/RH, six actuator role subsets, disabled goals, stale/missing, coupled conflicts, no equipment, full set |
| C2 | CLOSED_SCOPED — offline neutral profile compiler, deterministic legacy migration and host goal/capability qualification; unchanged board admission; published |
| C3 | HOLD — C3d DEV gate failures; see C3d closeout. Adaptive dynamics and joint decision candidate; real/calibrated evidence, compare fixed/adapted and Rule; justified Kaggle training/evaluation after local pilot; schema, artifacts, host parity |
| C4 | Hardware and active-profile qualification via H1/H2/H3; correlate actual consumed input, configuration identity, safety/denial and output execution evidence using existing telemetry; no host-only substitute |
| C5 | Local inference, bounded learning/persistence and qualified ML primary; ESP32 resource/deadline/recovery, H4 real trajectory and supervised evidence; independent Safety and Rule fallback; correlate predictions, observed effects and validated learning/model changes |
| C6 | UI convergence to Input / Targets / Output and truthful learning/decision diagnostics; history, charts and simple diagnostic export from existing data; full regression, visual acceptance and normal unskipped publication gate |

C1-C3 offline only. C3 and C4 evidence preparation may proceed independently
but physical gate order unchanged. Predictive dynamics plus bounded joint search
is a hypothesis, not a preselected algorithm. Existing MLP and Rule baselines.
[Kaggle](simulator/KAGGLE_EXECUTION.md) offline; ESP32 autonomous. No redundant
synthetic sweep.

## Detailed technical acceptance

[2026-12-11 source, ESP32-S3 and library review](AUDIT_STATUS.md) defines
reuse/benchmark criteria subordinate to C1-C6, not another work order.
C1 includes actual cadence and sample identity. C3a defines objective and
splits; C3b evaluates bounded installation prediction/learning and validated
state, C3c compares joint decision methods with justified offline Kaggle and
C3d chooses a qualified candidate using untouched holdout and resource
evidence. ESP-DSP is the first math candidate; ESP-DL/esp-nn/TFLM/emlearn
or TinyMPC/OSQP only on a demonstrated need. Current portable inference is
the baseline. Measure actual combined locked firmware, not isolated speed.
Optional Quick Learning simulated/replayed first and separately qualified
for any physical identification. Normal operation does not require it.
Existing hardware gates remain unchanged; no physical work in C0-C3.

C3/C5 acceptance also includes evidence-based confidence, drift readaptation, reuse of the existing Digital Twin, independently validated learning progress and measured dual-core resource optimization. See ML_FIRST_CONTRACT.md; these are not additional product workstreams.

## Physical gates (unchanged)

| Gate | Status | Boundary |
| --- | --- | --- |
| H0 | PASS historically | Authorized CrowPanel and isolation; revalidate conditions |
| H1 | PARTIAL | SD/stability scoped PASS, 90% BLE retained; stale/invalid, thermal and RF receiver/load open; native NVS operator-owned local follow-up (tool-blocked); Shelly intermittent |
| H2 | NOT ADMITTED | Supervisor-owned safe quiesce/emergency lock, physical qualification and applicable operator authorization |
| H3 | NOT ADMITTED | Authenticated IPO preview/activate/status/rollback; existing closed gate, no auto-apply from NVS |
| H4 | LATER | Real trajectories, independent execution/power alignment, adaptation/ML quality and supervised qualification |

M06 host integration is not physical acceptance. Preserve OutputSupervisor,
independent LampSafety (trip >=28 C; recovery <=26 C continuously 10 min),
fault locks, dwell, sensor freshness, execution truth and tool restrictions.
No repeat of blocked NVS, N3/IPO or BLE UI work. No flash/hardware contact in C0-C3.

See CURRENT_STATUS, NEXT_CHAT, CONFIGURATION_FLOW, TEST_LAB, ML_DECISION_REPORT,
HISTORY. [Superseded 2026-12-10 roadmap](https://github.com/MichalMatu/bloomml/blob/9be97900a6ff6b79b2fd9f74548faf7b93cda004/docs/PROJECT_ROADMAP.md)
preserves prior evidence. Historical research plans are not competing priorities.
Use main, GitHub Connector + Local Agent; no Codex, Work or GitHub Actions.
