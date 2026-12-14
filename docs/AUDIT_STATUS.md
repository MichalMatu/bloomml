# BloomML — historical repository audit and repair ledger

Dated evidence only; not active work orders. [CURRENT_STATUS.md](CURRENT_STATUS.md) and [PRODUCT_DIRECTION.md](PRODUCT_DIRECTION.md) define current scope. Historical gate/authentication statements do not require preserving obsolete mechanisms.

## 2026-12-11 — C2 execution closeout

C2 CLOSED_SCOPED offline execution; coordinator review/publication pending. [C2 checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md): 8192 neutral subset cases and full regression PASS. No native neutral activation, storage format migration, ML quality claim or hardware permission change. C3 not started.

## 2026-12-11 — C0/C1 coordinator closeout

C0/C1 CLOSED_SCOPED; C2 was the next slice at C0/C1 closeout (see C2 evidence above). [C1 evidence](checkpoints/2026-12-11-bloomml-c1-subset-qualification.md): legacy encoder and explicit incompatibility guard, Rule/fallback, diagnostic intent/feasibility and cadence evidence PASS; optional-goal ML quality, physical T-only without RH and adaptation remain unqualified. Existing Safety, model contract, hardware admission unchanged. No UX publication.

## 2026-12-11 — implementation feasibility and reuse review

Source baseline 9be97900a6ff6b79b2fd9f74548faf7b93cda004, prior local
UX and documentation preserved. This review is source/design evidence, not
a fresh native benchmark, dependency integration, model qualification or
physical permission. Quick Learning is an optional separately qualified mode;
Continuous Learning remains automatic.

### Native evidence and actual budget

CrowPanel N8R8, ESP-IDF 5.5.4, ESP32-S3 dual-core up to 240 MHz, 512 KiB
on-chip SRAM, 8 MiB flash and 8 MiB octal PSRAM (explicit allocator policy;
see PSRAM_MEMORY_POLICY). Board-specific compile-time configuration:
config/idf/sdkconfig.defaults.n8r8. Not all SRAM is allocatable.
Stage13Inference.h implements a portable, fixed-weight FP32 dense network
44->32->32->6 (ReLU and sigmoid), 2694 parameters, 2624 multiply-accumulates
and 10776 bytes of parameters; no external inference engine or on-device
training in this provider. Current lab provider delegates to it. The vendored
emlearn_runtime subset belongs to legacy EnvironmentModel; do not confuse it
with climate-v6 or add a second runtime owner.

Historical locked TL07 300-second run: 281 inferences, zero failures, mean
348 us, max 1025 us. Native productionRuntimeConfig in RuntimeAdapters.h
overrides generic 10 s default with 1.0 s; ClimateV6RealInputRuntime has a
1000 ms nominal loop delay, not a measured exact start-to-start interval.
At 1 s the observed mean/max inference represent 0.0348%/0.1025% of the
nominal interval; NOT whole-system CPU usage or headroom guaranteed for
learning. Reconcile elapsed time, sample identity and previous actual execution
when adding adaptive dynamics; do not train on repeated snapshots or assume
perfect periodic sampling. Preserve sensor freshness and loop deadlines.

Historical combined local HTTP/Wi-Fi 2026-12-07 baseline (PSRAM_MEMORY_POLICY):
internal free 70011 B/minimum 66475 B, largest 31744 B; minimum PSRAM 7996024 B;
main stack 2652 B remaining / 16384, HTTP 1596 B / 8192; 0/260 loop overruns,
max active loop 374246 us. Different build from TL07, not a current guarantee.
Keep existing >50 KiB steady internal free and >25 KiB largest block targets;
measure minimum internal/PSRAM, stack margin, binary size, p50/p95/p99/max
latency, loop overruns with BLE, AP/STA clients, SD and display together.
Do not relocate critical control/flash/ISR/DMA paths blindly into PSRAM.
No target for maximizing processor utilization.

Example FP32 parameter-only memory: 44/32/32/6 = 10.52 KiB;
44/64/64/6 = 29.02 KiB; 44/128/128/6 = 90.02 KiB. Activations,
workspaces, model conversion and optimizer/training state are additional.
No assumed speedup from quantization or larger network. Train only candidates
that address a measured quality gap; evaluate float vs quantized closed loop.

### Reuse and external components (selection, not installation)

| Component | Purpose and decision |
| --- | --- |
| Existing ClimateRuntimeController, ClimatePolicy, ClimateFeatureEncoder, estimators | Keep single owner, 44/6 baseline, validity, capability masks, execution reconciliation and Rule fallback. Add explicit goal enable masks (T/RH currently implicit, CO2 explicit), derive routes from roles, qualify selected policy/goal diagnostics. Contract changes require versioned schema and parity, not silent feature insertion. |
| Existing M03/M04/M05, IpoGraph, IpoOutputPlan, ConfiguredOutputEquipment | Reuse partial-source and all 128 output-subset tests, 2560 Rule decision cases, role/endpoint bindings, dwell and OutputSupervisor. Neutral compilation/migration needed; fixed Mint admission is not generic hardware admission. |
| Existing Stage27 telemetry, tools/test_lab_replay.py, IpoProfileNvsJournal | Reuse provenance/replay, storage-owner and validated journal patterns. Separate learned-state record and identity from operator configuration; no automatic active-profile apply. Existing runtime NVS recovery and power-loss boundaries require review; no erase-based qualification here. |
| Existing tools/ml/calibration.py, physics/, climate_training.py, climate_dataset.py, model export, mpc/optimizer.py | Reuse offline physics, training/teacher, model artifact and replay. Existing beam search is a Python reference, not an ESP32 implementation. Historical rejected ML/MPC results remain negative evidence. |
| [ESP-DSP](https://github.com/espressif/esp-dsp) | First external candidate for matrix/vector/dot-product math and estimator primitives; optimized S3 kernels exist. Benchmark scalar reference vs library with actual small dimensions; Kalman example is a reference, not a drop-in climate learner. |
| [ESP-DL](https://github.com/espressif/esp-dl) | Optional neural inference acceleration. S3 supports quantized paths; inspect actual operator support, export tooling, release/IDF compatibility and scratch usage. Compare against current FP32 provider, not a new concurrent engine. Does not provide installation learning or climate safety. |
| [esp-nn](https://github.com/espressif/esp-nn) / [esp-tflite-micro](https://github.com/espressif/esp-tflite-micro) | Alternative inference path if an exported architecture or benchmark justifies it. Do not stack redundant inference engines; INT8 performance examples for other networks do not predict our MLP speed. |
| [emlearn](https://github.com/emlearn/emlearn) | Existing pinned legacy dependency; lightweight C inference/export option for small models. No need to migrate current provider absent evidence. |
| [TinyMPC](https://tinympc.org/solver/solver/) / [OSQP codegen](https://osqp.org/docs/codegen/index.html) | Optional offline/embedded optimization candidates. TinyMPC solves convex quadratic MPC with linear dynamics; OSQP generated C has fixed problem dimensions/sparsity. Neither solves binary relay/dwell or nonlinear climate constraints automatically. Benchmark only if appropriate reformulation beats bounded existing candidate search; no unsafe rounding or alternate output owner. |
| [BOPTEST](https://github.com/ibpsa/project1-boptest) | Reference for closed-loop benchmark methodology, KPIs and disturbance scenarios; offline building simulation, not firmware or a substitute for calibrated growbox data. |
| ESP-IDF | Reuse existing timing, FreeRTOS/task/watchdog, capability heap and storage owners; avoid parallel services. See [external RAM](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-guides/external-ram.html), [watchdogs](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/system/wdts.html), [timer](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/esp_timer.html), [storage](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/api-guides/file-system-considerations.html). |

Prefer official Espressif components when justified. Before adding any
dependency record version/commit, license, ESP-IDF 5.5.4 and C++17 compatibility,
host/reference path, reproducible offline build and resource/parity evidence.
Use existing CMake/component ownership; do not upgrade SDK or import all
libraries merely because available. External docs reviewed, exact versions
and actual compatibility/build/latency still unverified.

### Ordered C1-C3 decision experiments (subordinate to PROJECT_ROADMAP)

C1: compare existing receipts against current core; cover independent goal
enable semantics, invalid/unobservable vs disabled, availability and partial
profiles, real elapsed time/samples, conflicts, binary intent vs observed
execution. No unnecessary rerun of already-qualified matrices. Contract
parity and qualified negative evidence, not a new parallel controller.

C2: neutral configuration/goal compiler, lossless legacy migration or explicit
rejection, existing selected input/role and output ownership. Verify all
supported subsets structurally offline. Never weaken physical admission.

C3a: freeze comparable objective and acceptance: enabled measurable targets
normalized by tolerances, unmet/uncertain goals, comfort tracking, switching,
energy measured or labeled proxy, faults, fallback and worst case. Reuse
historical MLP/Rule and simulator/replay as baselines. Do not evaluate on
burned holdout seeds. No assumed universal feasibility or guarantee.

C3b: small predictive dynamics candidate, learned response of temperature and
absolute humidity (derive RH/VPD), optional CO2 when measured, external conditions,
lag and disturbances. Compare bounded regression/recursive estimator to fixed
priors and compact neural predictor; uncertainty, excitation/identifiability and
chronological validation determine whether to trust an update. Preserve known
vs unknown execution; missing actual effect evidence cannot be treated as
training label. Define learned-state storage, version, endpoint/profile identity,
bounded checkpoint frequency, recovery/last-known-good, selective invalidation.
Passive learning first. Quick Learning optional; compare information gain and
control performance with passive learning in simulated/recorded evidence.
No physical calibration protocol or commands authorized by this review.

C3c: compare compact predictive joint action search with existing MLP policy
and offline MPC reference. Test a larger MLP/sequence model, ESP-DSP/ESP-DL
or solver only if an actual identified gap warrants it. Local CPU pilot and
predeclared splits/metrics first; then Kaggle for justified parallel scenario
evaluation, training and domain randomization. Reuse existing private runners
and export/parity, verify access/quota before launch. No private logs/secrets
uploaded. Prior 19/22 hard MPC failures and ML switching NO-GO remain relevant.

C3d: host closed-loop replay and resource estimate, exact artifact/contract
hash, frozen independent holdout, selected candidate and rejected alternatives.
No assumed new production authority. C4/H1-H3 and C5/H4 remain separately
qualified. On-board benchmark of the selected implementation in the full
locked composition, resource/fallback and recovery evidence before any
active admission. Quick Learning physical procedure, if pursued, separately
qualified; independent Safety always enforced. UX only C6.

Learning notes for operator: each closed work slice should report the ML concept,
what data enters, what is learned, how prediction and control are measured,
what failed, and why selected components/algorithms beat alternatives.

## 2026-12-11 — ML-first direction reaudit (source inventory)

Reviewed base 9be97900a6ff6b79b2fd9f74548faf7b93cda004.
Target [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md); not runtime qualification.

| Existing source/evidence | Gap / disposition |
| --- | --- |
| ClimateTypes / ClimateFeatureEncoder, 44/6 | Retain validity/freshness, trends, targets, six capability flags. T/RH always present, CO2 enable exists; explicit optional goals missing; target subset training/quality coverage not yet demonstrated. |
| ClimateRuntimeController / ClimatePolicy | Single joint inference, Rule fallback and projection exist. Current goal diagnostics attached to Rule; distinguish active ML diagnostics/execution. No test-only allow_unqualified_ml_active override. |
| ClimateActuatorStateEstimator / ClimateTrendEstimator | Fixed lag and trends, not learned dynamics. Reuse boundaries. |
| IpoGraph / IpoBoardAdmission / IpoOutputPlan | Typed roles and host foundations; legacy links/fixed Mint admission. Need neutral compiler/migration separate from board qualification. |
| Stage13ShadowProvider / TEST_LAB | Historical locked run 281 real calls, zero failures, mean 348 us, max 1025 us; inference scoped PASS, not learning or actuation acceptance. |
| tools/ml calibration, training, MPC | Reusable offline research, not local adaptation. Earlier ML candidates NO-GO, MPC 19/22 hard failures retained. |
| Replay, SD telemetry, execution evidence | Reuse bounded crosscheck; full real replay and independent power/actual execution alignment open. |
| Kaggle runners/notebooks | Actual historical R2/R4 dual GPU physics; new training not run, current access not checked. |
| Adaptive knowledge | No implementation found in reviewed runtime. Need estimator, uncertainty, identity, persistence/reload/invalidation and fallback. |
| UI/profile | Existing local draft preserved, no active apply; target removes manual climate links. |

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

C1 first compares the actual current code/test inventory to these receipts.
Do not rerun M03-M05 simply because the product direction changed. Add only
uncovered target semantics: independently enabled temperature and humidity
goals (CO2 enable already exists), shared joint objective, T-only and T/RH
with one available role, missing/disabled goals vs sensor failures,
partial inventory and ML diagnostics/model coverage. Re-run affected
existing tests after behavior changes and normal full gate before publication.
The availability masks alone are not evidence of trained/adapted decision quality.

Reuse rather than rewrite. Next C1 targeted offline gap tests; no blanket
retraining or physical admission. Predictive dynamics plus bounded joint
search is a candidate to benchmark. Hardware gates and tool restrictions unchanged.



As of 2026-11-07. Scope: `MichalMatu/bloomml`. Source baseline `main@d5044b712b9f7b56278c31f5770d853836089071`. Former research tip `73de11be282d40d03767275cc6a0891e58ed23f8`, merged into `main` by `fadf6614e54264ad9f45ca19ce8699683322bb23`.

## 2026-12-10 — quick repository QA and separation review

Exact reviewed source baseline: `a8c9a168fbe123d434074b99e449663a45268bdf`. Tracked-file inventory; source and test files separated, generated/vendor/reference/build artifacts excluded by path. Counts include comments and blank lines. Size flags are warnings, not automatic architecture failures.

| Scope | Files | Physical lines | Files ≥500 lines |
| --- | ---: | ---: | ---: |
| build/config/other | 25 | 3905 | 2 |
| documentation | 86 | 9511 | 2 |
| host/research tools | 173 | 41421 | 19 |
| libraries | 53 | 11753 | 3 |
| native climate | 289 | 33576 | 5 |
| other native / compatibility | 20 | 3093 | 1 |
| tests | 254 | 37060 | 8 |
| web source | 119 | 17061 | 2 |

### Largest tracked product-source files (warning inventory)

| Scope | File | Lines |
| --- | --- | ---: |
| native climate | `src/climate/runtime/network/RuntimeWifiProvisioningTask.cpp` | 609 |
| native climate | `src/climate/ClimateV6RealInputRuntime.cpp` | 595 |
| native climate | `src/climate/runtime/console/Stage28ServiceConsoleSystemCommands.cpp` | 587 |
| native climate | `src/climate/runtime/profile/IpoProfileJsonDecode.cpp` | 551 |
| native climate | `src/climate/output/control/OutputMaintenanceControl.cpp` | 541 |
| native climate | `src/climate/display/DisplayPresenter.cpp` | 464 |
| native climate | `src/climate/runtime/admin/NativeStatusJson.h` | 456 |
| native climate | `src/climate/display/DisplayRuntime.h` | 441 |
| libraries | `lib/growbox_clay_ui/third_party/clay/include/clay/clay.h` | 4454 |
| libraries | `lib/environment_control/src/EnvironmentSchema.h` | 1207 |
| libraries | `lib/environment_control/src/SafetySupervisor.cpp` | 759 |
| libraries | `lib/growbox_clay_ui/src/PageRenderer.cpp` | 427 |
| libraries | `lib/environment_control/src/climate/ClimatePolicy.cpp` | 417 |
| libraries | `lib/environment_control/src/FeatureEncoder.cpp` | 389 |
| libraries | `lib/environment_control/src/EnvironmentTypes.h` | 350 |
| libraries | `lib/ipo_profile/src/IpoGraph.h` | 310 |
| web source | `web/src/components/ui/sidebar.tsx` | 707 |
| web source | `web/src/chamber-3d/components/fans/fan-geometry.ts` | 680 |
| web source | `web/src/pages/ipo-setup-page.tsx` | 489 |
| web source | `web/src/chamber-3d/components/lights/light-geometry.ts` | 470 |
| web source | `web/src/domain/ipo-profile.ts` | 469 |
| web source | `web/src/chamber-3d/core/scene-tokens.ts` | 451 |
| web source | `web/src/chamber-3d/materials/pot-pbr.ts` | 440 |
| web source | `web/src/pages/setup-page.tsx` | 437 |
| host/research tools | `tools/panel/static/js/form.js` | 1103 |
| host/research tools | `tools/ml/io_ladder_audit.py` | 919 |
| host/research tools | `tools/ml/panel_endpoint_audit.py` | 873 |
| host/research tools | `tools/ml/profile.py` | 872 |
| host/research tools | `tools/ml/twin/config.py` | 851 |
| host/research tools | `tools/ml/board_engine_audit.py` | 783 |
| host/research tools | `tools/check_native_admin_browser.py` | 751 |
| host/research tools | `tools/ml/simulator.py` | 652 |

### Reviewed ownership hotspots

- `ClimateV6RealInputRuntime.cpp` (595 lines): composition/boot plus conditional services and outer loop. Extract focused composition/lifetime helpers only when touching the affected area; preserve static object lifetimes, boot order, hardware gates and RAM placement.
- `RealInputRuntimeCoordinator.cpp` (325 lines): cycle tick spans schedule, safety, lifecycle, persistence and telemetry; orchestration is legitimate, but separate projections/helpers rather than add policy. No hot-path refactor in this QA.
- `EspLocalHttpPanel.cpp` (427 lines): route dispatch is long; future changes should keep admission checks and route-specific DTO encoding separate, with one listener and no output authority.
- `IpoSetupPage.tsx` (489 lines): already delegates six views and graph transformations, but page still owns draft/import/export orchestration. Future UX should extract coherent draft actions/hooks only if needed, not split by arbitrary line count.
- `NativeNetworkPage.tsx` (265) and `NativeAdminPreview.tsx` (224): presentation views separated from page lifecycle; preserve module dependency direction. `ClimateRuntimeController.cpp` (118) and `RealInputRuntimeComposition.cpp` (173) illustrate earlier focused extraction.

### Verification and decision

- Existing architecture gate PASS; complete web gate and native-admin build completed successfully before publication. Mandatory unskipped pre-push gate is required for publication (Python non-hardware, host C++, display, Stage28D, clang-tidy and IDF builds); authoritative terminal receipt: `la-bloomml-repo-qa-docs-separation-20261210-v1`.
- No product code refactor is justified from size alone. This is a quick architecture/size audit, not a line-by-line proof of every dependency, class or function. Large legacy/research/generated/test files are not automatically production defects.
- No new physical tests, flash, network configuration, actuator commands, or ML/IPO authorization. H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. Next UX visual review, not another stabilization sprint.

## 2026-12-10 — final separation disposition

The earlier inventory is a historical size warning list; it included nested pinned Clay third-party code and generated schema headers, which are not refactor candidates. The quick review identified two independent, low-risk translation-unit seams and implements them without changing method bodies or ownership:

- RuntimeWifiProvisioningTask.cpp: move the existing SNTP callback/mailbox and four clock methods into RuntimeWifiNetworkClock.cpp. The same provisioning owner, lifecycle, generation checks, lock and timing remain; no new state/task or RTC authority.
- Stage28ServiceConsoleSystemCommands.cpp: move read-only printStatus and its stack helpers into Stage28ServiceConsoleStatus.cpp. The existing command owner, sensor/RF/RTC handlers, logging format, memory behavior and protocol remain unchanged.

Other size warnings reviewed and intentionally retained: ClimateV6RealInputRuntime (boot composition/static lifetime/outer loop; extraction risks reordering hardware/PSRAM ownership), IpoProfileJsonDecode (cohesive strict parser, bounded typed graph), OutputMaintenanceControl (one safety-sensitive maintenance state machine), RealInputRuntimeCoordinator (one-cycle orchestration), EspLocalHttpPanel (admission/dispatch; no unnecessary change to verified HTTP path), IpoSetupPage (already split views/graph, defer draft orchestration changes until concrete UX need; do not retry blocked N3), vendor/generated/legacy/3D/research modules (not this product UX path). Size alone is not a defect.

Verification required before publication: exact textual relocation of methods, architecture guard, full normal unskipped quality gate, and local HTTP/Shelly/locked profile compilation with existing assets/model. Terminal evidence: la-bloomml-separation-closeout-20261210-v1. No physical deployment, no change to 90% BLE, Rule, LampSafety, output authority, ML Shadow or IPO gate. H1 remains PARTIAL. The 3D research bundle warning remains separate from the embedded native-admin bundle.

## Reconstructed state

- Main: stable production climate-v6 with Rule authority, configured-output safety and CrowPanel observer. Recent main history: the last 7 and 30 days contain the Nov 3/Nov 5 manual-only CI/storage commits; larger 90-day history includes display, architecture, ML decisions and performance tooling.
- Research at its historical tip: 110 commits ahead of the common base with physics R4, Kaggle 2×T4, datasets and MPC. The full research ancestry is merged into `main`, but **none of this is production firmware authority**.
- Local Agent: `agent-control:.agent/status/daemon.json` observed idle with no active task; daemon 4.20.16 on 2026-11-07. No hardware/Mac/Kaggle task launched as part of this audit.
- Archive: Library snapshot `growbox-source-deb68799899450d248b7e300e2bc20374b42ba8a.tar.zst` checksum verified; it predates current main and is NOT an exact current-main checkout. Several target panel files match current main blob SHAs.

## Confirmed issues and actions

| Finding | Action | Verification |
| --- | --- | --- |
| Two separate research/admin interfaces are presented without a single production setup path | `PRODUCT_DIRECTION.md`, revised readmes and roadmap describe explicit ownership; no dangerous schema conversion | Documentation and source-inventory review |
| v4/v5/v6 contracts are conflated in browser text and `web/README.md` | Corrected browser wording, fallback filename, source-of-truth label; clear research-only v5 disclaimer | Offline web snapshot: typecheck, lint, 104 Vitest tests, production build PASS |
| Local serial panel accepted cross-origin POST and unbounded Content-Length | Same-origin / fetch-site check, loopback Host check, JSON-only POST, 256 KiB body cap; regression suite | Local 62 focused pytest checks PASS using pyserial import stub |
| Main README described display Phases 1–3 as current despite 4–6 being integrated | Documentation correction | Source status cross-check |
| Research MPC gate not satisfied (19/22 hard scenarios FAIL, physical fidelity UNKNOWN) | Preserve research isolation; document promotion criteria and next retest | Existing checkpoint only; **not rerun** |
| Physical button and SCD41 qualification open | Preserve as open physical gate | **Not run** |

## Evidence boundaries

The panel suite was run in ChatGPT Linux Sandbox from the checksum-verified archived snapshot with exact-current-main panel server and existing relevant tests (matching Git blob hashes); the sandbox lacked pyserial, so an **import-only stub** was used and no real serial transport was tested. The new HTTP security tests used loopback ThreadingHTTPServer.

The web quality gate ran against the archived offline dependency snapshot and patched v5 UI text: `pnpm gate` (typecheck, ESLint, 104 Vitest tests, build) PASS; bundle-size warning for 3D remains. This is not an exact-current-main clean-room build. No current-main ESP-IDF build, end-to-end browser-to-firmware setup, physical sensor/output test or fresh Kaggle MPC benchmark has been demonstrated here.

No claim of a full repository audit or hardware qualification is made. Do not disable gates or silently convert UNKNOWN/BLOCKED into PASS.

## Remaining audit work (bounded, not repeated)

1. Fresh exact-HEAD source/dependency snapshot; full project layout/dependency/security inspection and all relevant host/web/IDF gates.
2. Local Agent host preflight + authorized SCD41/buttons physical qualification when hardware/operator conditions are available.
3. Device-profile design with explicit v4/v5/v6 isolation; prototype only after contract and acceptance tests.
4. On `main` under isolated `tools/ml/`: confirm merged-head regression, analyze 19/22 MPC failures, then bounded CPU/GPU/Kaggle research. Do not activate unqualified MPC in firmware.

## Checkpoint discipline

This is a scoped repair checkpoint rather than a false "all gates green" declaration. Current source HEAD must be fetched anew before a subsequent change, and final commit SHA is reported by the publisher rather than embedded recursively in this file.

## Consolidation (2026-11-07)

Two-parent merge `fadf6614e54264ad9f45ca19ce8699683322bb23` retains previous product main `5e4db5af736e9c18d69d451496694fa6aff11743` and experimental tip `73de11be282d40d03767275cc6a0891e58ed23f8` as parents. All 72 research-only modified/added paths were copied by exact blob SHA; the three overlapping active docs were reconciled. Existing product code remains unchanged. Research branch was deleted after successful Local Agent ancestry/blob/quality verification (`la-bloomml-main-consolidation-20261107-v2`, done/exit 0); no other work branch remains. Never infer hardware qualification from this merge.

### Exact-main cleanup verification

At main `8ed884a56c91fcd8650796cdb3db7ea4cbf37312`, Local Agent result `agent-control:.agent/results/la-bloomml-main-consolidation-20261107-v2.json` confirms: Git ancestry PASS, 69/75 research-changed paths byte-identical (the remaining six are intentionally reconciled/updated Markdown), production code unchanged, Python research compileall PASS, **37 MPC unittest PASS**, **18 dataset unittest PASS**, clean checkout, and successful remote deletion of `research/simulator-fidelity-kaggle-20261103` via normal `git push --delete`. Remaining branches: `main`, `agent-control`, `gh-pages`. This is scoped verification, **not** firmware or all-tests PASS.

## 2026-11-07 configuration draft sprint

Mapped actual TP357/SCD41/Xiaomi/DS3231 inputs, fixed RF433 sockets and day/night Mint control from source, then added an offline `DeviceProfile` v1 schema, example and simpler browser draft on `/` (research v5 retained under `/lab/v5`). One canonical matrix: `docs/CONFIGURATION_FLOW.md`. No profile apply/NVS/live readback in firmware. At operator request **NO test suites, typechecks or heavy builds were executed for this sprint**; newly added source remains UNVERIFIED until a separately requested qualification.

## 2026-11-07 IPO Foundation v2 source-only

Added bounded DeviceProfile v2 schema/example, driver catalog, prioritized signals, typed process-to-output links, import/migration, new browser homepage and unlinked portable C++17 DTO/graph arbiter. Canonical `docs/CONFIGURATION_FLOW.md`. No production runtime/physical output changes. No tests/typecheck/builds run per operator direction; code not executable-qualified. Firmware v2 parser/NVS/apply/readback remains OPEN.

## 2026-11-07 IPO Runtime Bridge 1/2 — scoped evidence

Source changes introduce shared typed Mint-compatible runtime schedule owner, read-only console status, CrowPanel read-only graph admission/priority freshness selector and an **uninvoked** bounded full-profile wire codec + dual-slot NVS journal. This is not an applied v2 user profile. No new tests, typechecks, heavy builds or physical deployment per operator direction; all executable gates for this new source remain OPEN/UNVERIFIED. Do not confuse adding NVS code with durable profile activation or RF verification. Checkpoint: `docs/checkpoints/2026-11-07-bloomml-ipo-runtime-bridge.md`.

## 2026-11-07 IPO Runtime Bridge 3 — NOT QUALIFIED

Strict cJSON device-profile v2 decoder (schema/fields/ID and CrowPanel admission) and dormant stage-only coordinator added; current in-RAM Mint schedule fingerprint included in read-only console status. Code is not called for active configuration; no test, build or hardware acceptance of these additions performed by explicit user instruction. Full JSON labels are not preserved by binary runtime snapshot. Do not mark production v2 enabled.


## 2026-11-07 IPO Runtime Bridge 4 qualification

Read-only IPO NVS boot inspection, reference-graph filtering of actual TP357/SCD41/Xiaomi observations and UART source-validity provenance added. No use of journal commit, profile activation or new actuator driver. This *does* affect real-source freshness semantics and is untested/unbuilt/undeployed per user's previous instruction; cannot mark production safety as PASS for modified code. Checkpoint: `docs/checkpoints/2026-11-07-bloomml-ipo-runtime-bridge.md`.

## 2026-11-07 B5 IPO Quality Gate (source, **unqualified**)

Changed strict board admission: CO₂ input required, exhaust capability cannot be false; bounded raw reading count/float projection; 32 KiB UTF-8 JSON parser alignment and browser reference-only compatibility report with precise size/byte-label checks. Added cached NVS record CRC32, separate active-vs-stored readback and human-readable UART status. Added focused portable C++ and Vitest tests only. **No test execution, typecheck, lint, builds or physical flash** at operator request; PASS is NOT claimed. See `docs/checkpoints/2026-11-07-bloomml-ipo-quality-gate-b5.md`.

## 2026-11-07 — General repository repair sprint

- Preflight clean `main@54c486d`, 911 tracked files, 148 commits / last 7 days, 148 / 30 days, 968 / 90 days (Mac git log). Three small fixes `cf1c434`, `196c305`, `4aadf5f` repaired four TS button-size errors, 96 ESLint style violations and diagnostics GET/old-cache false success. No new product features or active output changes.
- Web `196c305`: 114/114 Vitest, typecheck, lint, build **PASS**, with nonfatal 3D chunk-size warning; panel `4aadf5f`: 135/135 pytest **PASS** in isolated venv; host C++/display `cf1c434` **PASS**; IPO preflight `54c486d`: 3/3 CTest **PASS**. Mac exact-source clean clones, not Linux pack or physical acceptance.
- Unqualified: exact-HEAD ESP-IDF firmware build (Mac `idf.py` not on PATH), `clang-format`/`clang-tidy`, broad dependency advisory scan, manual browser-to-device E2E and physical H0-H3; `/dev/cu.usbserial-120` absent. No formal claim to exhaustive correctness of all 911 files.
- [Checkpoint](checkpoints/2026-11-07-bloomml-general-repository-repair.md); [NEXT_CHAT](NEXT_CHAT.md). Maintain Rule/OutputSupervisor authority and closed production IPO activation.
