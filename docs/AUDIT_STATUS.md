# BloomML — repository audit and repair ledger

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
