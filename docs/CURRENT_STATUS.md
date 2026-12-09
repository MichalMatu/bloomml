# BloomML — aktualny stan

**2026-12-09 · źródło: `MichalMatu/bloomml` / `main`**

**STATUS: H0 PASS / H1 PARTIAL / IPO ACTIVATION CLOSED.**

## 2026-12-09 — Native admin UX3 functional screen cleanup CLOSED_SCOPED

Operator-requested initial screen organization and obvious UX fixes are implemented and offline-qualified. Baseline 84fa0d9; exact final production source 05a40b190dd723fd85a543168740041fd0461535. Seven incremental production commits on main: d23b03a (stale Wi-Fi selection), 4db23a1 (Dashboard hierarchy), a74ef4c (functional navigation), db75c8e (diagnostics), 4e1a54d (profile and feedback), bac0478 (network read-only visibility), 05a40b1 (mobile keyboard/focus and heading cleanup). No new dependencies, new styling system, firmware logic, network configuration or physical output change. All publications passed the normal pre-push gate.

- Native local HTTP navigation now has ten functional screens: Dashboard, Sockets, Urządzenia, Sygnały, Wyjścia, Procesy, Cele, Network, Diagnostyka, Profil. Device, signal, output, process and target screens edit a single shared offline draft; profile identity, validation and file import/export live in Profil. Draft state survives navigation and feedback is visible in the editor. Research root retains tab composition; build checked, not separately browser-qualified. Diagnostics is read-only local status, separate from Dashboard; no duplicate polling owner. Safety and ML Shadow authority remain visible; Rule/Shadow comparison is expandable. No new live controls.
- Stale or unsupported Wi-Fi scan selection is explicitly unavailable and blocks save until a current supported selection or manual entry. Fresh read-only setup-access evidence hides Wi-Fi/AP forms; loss of observation retains only the last observed form shape with disabled controls. Existing admission and request logic unchanged.
- Mobile sidebar Escape failure reproduced in both themes; removed tooltips where they were hidden anyway, retained desktop collapsed tooltips and explicit accessible names. Focus returns to the opening button after Escape or navigation. Four duplicate draft card headings replaced with descriptive headings. No CSS additions.
- Final web gate: 189/189 Vitest across 23 files, design guard 13/13, architecture guard 4/4, TypeScript, ESLint, Vite PASS. All six offline browser scenarios PASS (IPO ordinary draft roundtrip, inventory, layout, dashboard/diagnostics, network and dialog); desktop/mobile with both themes for layout 40/40. Mobile keyboard Escape and focus return 2/2 themes each. The final screen audit captured 40 screen variants plus two mobile menus (42 images), checked one matching page title per screen, simple control-name presence heuristic and no measured horizontal overflow/clipping. This is not a full accessibility audit or visual approval. [Qualified candidate](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ux3-menu-accessibility-headings-20261209-v2.json), [exact publication](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ux3-menu-accessibility-headings-publish-20261209-v1.json), [final screen receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ux3-final-screen-review-20261209-v3.json).
- Native package 225842 packed / 601528 raw bytes; 262144 packed maximum; +1376 packed bytes versus cleanup package 224466, +2903 versus UX2 baseline 222939. Exact manifest SHA256 1b2ab13fe246a8d221346a7cc5750aa722b90bf266da439391eb26f9f5e241f0, retained at build/ux3-menu-accessibility-headings-publish-20261209-v1. Final synthetic screenshot files and review.json (source/manifest/hash inventory) retained locally in build/ux3-final-screen-review-20261209-v3. Preserve before build cleanup. Earlier review v1 stopped on mobile Escape; v2 captured evidence of the failure; v3 passed the mandatory checks. Screenshots have not been manually inspected/accepted by the operator or assistant.
- Remaining UX decisions: visual approval and any specific feedback, language consistency (existing mixed Polish/English retained), potential further simplification of dense mobile device/signal forms. No speculative next refactor or repeated passing tests merely for polling. Existing global lint backlog, import race HOLD, real-device and research browser qualification limitations remain. Installed source remains ead1895ea048f66f9c02e0a33c47786b16bfd58a; H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO activation CLOSED. No flash, network change or physical output action. Next: operator review of final screenshots or local preview, then explicitly scoped feedback.

## 2026-12-09 — Frontend cleanup and modularity CLOSED_SCOPED

Operator-approved pre-UX code cleanup is complete within the native admin/IPO frontend scope. Source baseline a7d114a; qualified source 8b71f54; architecture guard 91807e9. Six commits on main: b9c78d3, 63dc79b, bbfd331, 3cd216b, 8b71f54, 91807e9. No new dependencies or styling system; page owners retain session, polling, form state and draft orchestration. Extracted presentation modules live in components/ipo-editor, components/native-network and components/native-admin; pure draft graph transformations in domain/ipo-draft-graph.ts.

- Main page sizes: IPO 1318 → 456 lines, Network 557 → 265, Native Admin 322 → 211 (2197 → 932 lines, -57.6% combined). Extraction adds explicit typed interfaces; total production LOC is not reduced (511 net additional source lines across the changed frontend files, excluding the new tests). No size-only rewriting of third-party, research or generated code.
- Structural re-audit at 3cd216b: 102 non-test TS/TSX modules outside the shared UI primitives; no candidate import cycles, reverse domain/component/page edges, identical source files >=30 lines or identical normalized function bodies >=30 lines in scanned scope. This is a limited static scan, not whole-repository proof. The two unresolved scan candidates are CSS side-effect imports. New maintained architecture test at 91807e9 covers local TS imports (including literal dynamic imports), layer direction and cycles, with a synthetic negative control.
- Frontend gate: 189/189 Vitest across 23 files (179 baseline +6 graph regressions +4 architecture guards), TypeScript, ESLint, Vite PASS. Last production-changing candidate 8b71f54 passed offline IPO roundtrip, inventory, network scan/recovery, dialog desktop/mobile and layout 16/16; rebuilt manifest matched at publication. Test-only 91807e9 did not require a new browser run. Normal pre-push quality gate (pytest, host, ESP-IDF build, clang-tidy) passed on all six publications. [Structural receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-frontend-structural-reaudit-20261209-v1.json), [graph publication](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ipo-draft-graph-publish-20261209-v1.json), [architecture test](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-frontend-architecture-guard-20261209-v1.json), [architecture publication](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-frontend-architecture-guard-publish-20261209-v1.json).
- Exact native package at 8b71f54: 224466 packed / 597295 raw bytes; 262144 packed maximum; +1527 packed bytes versus UX2 baseline (~0.7%). Manifest SHA256 ff20f5e95734fa36d1f7929df1ada7fcafd570781d48ea2cddf610f93176410a, retained in build/ipo-draft-graph-publish-20261209-v1. No installation.
- Remaining technical debt: initial all-file pre-commit auto-edited 92 tracked files and failed (historical lint/format backlog); exact reversible patch retained at build/cleanup-review-20261209-v1/precommit-autofix.patch, SHA256 9726ab578527428e6a8917e33dd8d5e1143adf20b4cc26e2d16b431b28056d66. Those edits were reviewed and reversed to a clean base, not published; the global all-file lint gate is not claimed PASS. Broad cleanup remains a separate scope. IPO Processes and Wi-Fi cards have 17/16 explicit props; defer grouping until real cohesion benefit, not a cosmetic metric. Existing research 3D chunk warning (~1083 kB minified) remains. Async draft import race HOLD unchanged; no new claim of qualification.
- Next: visual review at http://localhost:5174/native-admin.html and concrete UX feedback. Earlier 36 screenshots remain captured, not accepted; post-refactor browser/layout evidence is not visual acceptance. No repeat passed suites solely for polling. Installed source remains ead1895ea048f66f9c02e0a33c47786b16bfd58a; H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO activation CLOSED. Rule authoritative; ML Shadow only. No live hardware, network or output changes in this cleanup.

## 2026-12-08 — Native admin UX 2.0 source checkpoint

Operator-approved UX overhaul: dashboard-01-inspired official shadcn Sidebar/Sheet, Nova theme and existing shared layout tokens; Dashboard metric cards, separated Sockets inventory, six IPO Tabs, responsive Network cards and AlertDialog for dependent draft-device deletion. No feature-level custom CSS, new runtime dependencies, change to hardware authority or network configuration. Four layout commits published through 8e8f726; dialog and maintained regression are included in this checkpoint.

Software evidence: shell navigation desktop/mobile; dashboard 4/4; Sockets inventory recovery/malformed response 2/2 and layout 4/4; IPO six tabs × desktop/mobile × light/dark 24/24 layout observations and ordinary draft import/export 2/2; Network scan recovery 2/2, layout 4/4 and Internet-time pending/confirmation/failure/access denial 2/2; alert dialog cancel/Escape/confirm/focus 4/4 and maintained scenario 2/2. Final design system 13/13, targeted ESLint, TypeScript and native-admin build PASS. All browser fixtures isolated from physical devices. Existing async import race HOLD is not waived by ordinary import/export PASS.

Final eight-asset package 222939 packed bytes / 262144 maximum; 594350 raw bytes. Local manifest SHA256 0eebe8b0e82ddca226b8770d2564f851f4deb555bd43dc68972f3efd38330c87, retained at build/ux2-native-admin-final-20261208-v1. Final evidence receipt: [la-bloomml-ux2-final-evidence-20261208-v1](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-ux2-final-evidence-20261208-v1.json). 36 synthetic-fixture screenshots retained locally at build/ux2-visual-review-20261208-v1; captured, not visually accepted.

Next: operator visual review of localhost:5174/native-admin.html; address specific feedback if any. Do not repeat qualified scenarios solely for another status poll. No flash, live network changes, physical output commands, new hardware admission or IPO activation. Installed source remains ead1895ea048f66f9c02e0a33c47786b16bfd58a; H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. Rule authoritative, ML Shadow only. UX implementation and offline technical evidence complete within recorded scope; visual acceptance and real-device deployment remain open.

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

**2026-12-07 — Network MVP and TL08 CLOSED_SCOPED; remaining hardware tests DEFERRED by operator.** Host runner published `ac368a6df17e152c6be75465971192e6f8fc653c`, 19/19 focused tests and normal pre-push quality gate PASS. Live read-only LAN API PASS on installed `ea5f7e7`, boot 0000000099458889, AP+STA, WPA2, setup access denied on LAN. Protected AP client/DHCP after reboot independently observed (rollback preflight receipt). AP client interface absent on Mac; en0 is active and carries controller LAN traffic, Ethernet en3/en4 inactive. Operator directs: do not disconnect Internet, change host/router networking, prolong Wi-Fi qualification or require further manual tests; record remaining physical AP/STA/AP+STA transitions, invalid-profile recovery, same-boot reconnect, negative AP authentication and isolated fixture automation as deferred backlog, not PASS. No code change or flash needed. Continue with independent local-panel functional closeout and evidence consistency review, without reopening passed tests. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED; no new output or ML authority.

**2026-12-07 — AP security and protected AP+STA persistence, scoped hardware PASS.** Owner confirmed phone panel works with and without AP password. Independent observation on installed source `ea5f7e7bf399e73335c372f0505995d6d9d11c31`: boot 000000005c2e0fc2, protected WPA2 (auth 3), one AP client, DHCP up, joins 2, leaves 1, assignments 2, saved operation. Exact registered USB chip/image and partition verification without writing flash established new boot 0000000099458889; AP+STA, LAN 192.168.0.19, AP 192.168.4.1, protected AP, internet-time enabled and local HTTP recovered; operation idle. [AP receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-mvp-ap-security-owner-confirmed-20261207-v1.json), [USB reboot receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-mvp-usb-persistent-wifi-boot-20261207-v1.json). This supersedes earlier pending AP-password/reconnection statements. No fresh post-reboot phone association measurement, no independent wrong-password negative control, no live AP-only/STA-only transition or same-boot STA interruption. Current console intentionally rejects legacy USB Wi-Fi provisioning in local HTTP mode; do not bypass admission, extract credentials, mutate NVS or change shared network. Three-mode implementation and recovery host tests remain qualified within their recorded scope. Full hardware qualification and visual acceptance remain open. No source/firmware changes needed for this documentation checkpoint.

**2026-12-07 — Network UX corrections installed, scoped PASS.** Current installed product source `ea5f7e7bf399e73335c372f0505995d6d9d11c31`, image SHA256 `dde53912549b4cf8574ddba8b9d7ada6b5ec11a68c107bd5f9e4df79bdbc69a3`, 1799936 B, 57% partition free. Two reproduced UI defects fixed: misleading Wi-Fi trial feedback for other settings, disappearing protected-AP control during status read outage. Generic operation evidence avoids asserting a retained prior profile on ambiguous failure. Fresh admission still required; CSS, fonts, firmware networking policy and model unchanged. TypeScript, scoped ESLint, build, six synthetic browser configurations, standard publication gate, exact build and guarded installation PASS. Post-install boot 000000005c2e0fc2, AP+STA, open AP, DHCP active, internal heap 70107 B, largest 31744 B. No AP clients/joins/leases observed after reboot, so phone reconnection and protected AP are not yet qualified. Earlier phone/scan PASS remains scoped to preceding image. [Install receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-mvp-network-ux-evidence-install-20261207-v1.json), [post-install evidence](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-mvp-network-ux-post-install-ap-evidence-20261207-v1.json). Older installed-image and active UX-review statements below are historical. Stop expanding the local panel MVP; remaining Wi-Fi mode/recovery and owner visual acceptance require the normal phone AP path. No flash solely for docs.

**2026-12-07 — Wi-Fi scan continuity fix installed; owner-assisted scoped PASS.** Current installed product source `c98789ecd6bc5ad99c1df285defadfc8cfce8f23`, image SHA256 `f38ebbfa54e3b5f5e34804a9094b25ee0ddcfcb5af147e1c3e9bb1ba0820990d`, 1799968 B. Active scan dwell 30–60 ms, home dwell 100 ms, coexistence background scan enabled. Standard publication gates, exact build, locked installation and owner phone scan PASS. Independent post-scan observation: boot 0000000039c755bf, one AP client, one DHCP assignment, zero leaves since boot. Scan timing not captured. Latest LAN status remains AP+STA, open AP, outputs locked; scan read on LAN correctly denied (403). Password protection and full mode transitions/reconnect remain operator-assisted, not admitted as PASS. Continue independent offline UX review without changing the connected phone, network or firmware. [Scan qualification checkpoint](https://github.com/MichalMatu/bloomml/blob/a037184109509feb39348c18950fd0175befbcf3/.agent/handoffs/BLOOMML_2026-12-07_SCAN_AP_QUALIFICATION_CHECKPOINT.md). Installed-image and AP-association statements below are historical, superseded by this entry.

**2026-12-07 — R1–R3 published, installed, scoped PASS.** Current installed product source `bbec71899b6e5f84477f26de95c04f09de4fb830`, image SHA256 `b7e0ada31237095798e684a5a9e9d87b4e9bf7bf50a825ebe94c26f7ece67f17`. R1/R2 recovery and R3 Wi-Fi persistence qualification: focused host regressions, 27 R3 cases with active assertions, owner decision negative control, actual ESP32 TUs and standard pre-push gate PASS. Guarded exact-image install and locked boot/assets PASS. Runtime AP+STA, RTC valid, 0/260 loop overruns, internal free 70011 B, minimum 66475 B, largest 31744 B; minimum PSRAM 7996024 B. UART summary parser failed on an interleaved task line; two complete 18-task snapshots are valid. No physical Wi-Fi fault injection or full transition acceptance. Direct AP interface on Mac absent; owner phone test needed. Preserve existing HTTP/AP admission and avoid household network changes. [Installed checkpoint](https://github.com/MichalMatu/bloomml/blob/1f4b52a5c4d160c9453b1bd2ffee3c4aae69212a/.agent/handoffs/BLOOMML_2026-12-07_WIFI_R3_INSTALLED_CHECKPOINT.md).

**RTC retention and natural hourly SNTP — scoped PASS on preceding image 6991ae8.** Operator-confirmed USB removal after durable OFF, new boot, valid advancing RTC, no successful NTP write: elapsed 2143.570 s host versus 2143 s RTC. Re-enable and natural 3600 s SNTP sample observed in same boot; no repeat needed. Battery voltage and actual unpowered duration not independently measured. Reconnect generation still open. Earlier INCONCLUSIVE attempt and installed-image statements below are historical, superseded by this entry.

**2026-12-07 — Internet time preference, scoped software PASS.** Network setting default ON, durable independent preference, OFF blocks SNTP without changing Wi-Fi; existing AP configuration admission retained. 10 Vitest, 3 host CTest suites, desktop/mobile synthetic browser checks, 4 ESP32 target compilation units PASS. At that software checkpoint, full image deployment and RTC retention were pending; superseded by the current results above. See [NEXT_CHAT.md](NEXT_CHAT.md).

**2026-12-07 — overnight software CLOSED_SCOPED / N3 HOLD.**
Six source commits, 21 demonstrated negative cases corrected, current-bundle offline IPO/Inventory/Network desktop/mobile and layout 16/16 PASS. Exact software source `3f51acc1ce57f3935e970e1ab45ff8cc5df70759`, manifest SHA256 `4d530b8f30202072c8e90c06bb272587b27f114373c2becd8cc1443a693ac8bb`. N3 async import ordering remains blocked by tool policy; not implemented or tested. At the overnight software checkpoint no new firmware had been installed; see the current installed source above. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. See [NEXT_CHAT.md](NEXT_CHAT.md) for precise receipts, limitations and operator-assisted gates.

**2026-12-06 — functional browser MVP and responsive layout scoped PASS.**
Offline IPO roundtrip and inventory disconnect/recovery passed at desktop/mobile; layout measurements passed 16/16 across four tabs, two widths and both themes, with no measured overflow or clipping. Exact qualified packaged assets, synthetic fixtures, no device contact. No code change or reflash needed. See [NEXT_CHAT.md](NEXT_CHAT.md) for receipts and remaining operator-assisted AP/DHCP, visual and physical gates. H1 remains PARTIAL, IPO activation CLOSED.

**2026-12-06 — local clock status installed and scoped hardware + live browser PASS.**
Exact source 217a905e, installed SHA256 73dff13b7e9d3f96c97bfbd57a894935a3c0f5beb8839bbab2c36b010918679b. RTC valid and progressing; already-in-sync boot correctly skipped NTP write, null historical timestamp; desktop/mobile viewport DOM smoke PASS. All eight live assets exact, zero loop overruns or RTC read errors, 91 ML Shadow inferences without failures. See [NEXT_CHAT.md](NEXT_CHAT.md) for receipts, resource margins and rollback. At that historical checkpoint battery retention, SNTP reconnect/hourly behavior, phone association/DHCP and physical acceptance were open. No full visual acceptance, no automatic output authority or IPO activation. This supersedes older installed-image statements below.

**2026-12-06 — combined local HTTP + ML Shadow installed, short locked hardware qualification PASS.**
Wi-Fi power-save disabled in local HTTP profile; exact image and rollback recorded in [NEXT_CHAT.md](NEXT_CHAT.md). All eight assets verified, three consecutive JS transfers, 91 inference calls without failures, numerical parity PASS, zero loop overruns, both Shelly channels recurring read-only. Residual network timeouts and AP association/DHCP remain open; physical button and receiver/load acceptance are not established. Rule authoritative, no automatic physical outputs, IPO activation closed. H1 PARTIAL. This supersedes older installed-image statements below.


**2026-12-05 — extended local HTTP network MVP software-qualified; hardware acceptance open.**
The existing native panel now includes a Network page with AP, STA and
AP+STA configuration, scan/manual SSID, WPA2 setup AP, NVS persistence,
association confirmation and recovery. Hardware status is still read-only;
IPO remains a local draft. Configuration writes are restricted to the setup
AP, with no credential readback. The physical e-ink System page presents
the unique AP credentials; normal setup does not require USB. Ordinary
NVS is not encrypted at rest. Existing React/shadcn UI and global theme
remain the only styling system.
Receipt la-bloomml-wifi-mvp-integration-20261205-v2: four browser simulations
(mobile/desktop, light/dark), 24/24 native C++ suites, 24/24 Python tests,
NVS and five architecture gates PASS. The preceding v1 receipt passed
135/135 frontend tests. The linked candidate retains 63% app partition.
The exact-source image at 52b2b8f was rejected for hardware acceptance
because its cached e-ink setting was disabled. The isolated HTTP build
must enforce the display-enabled configuration before flash.
No new physical tests or flash occurred. See [NEXT_CHAT.md](NEXT_CHAT.md)
for exact-build and hardware acceptance instructions.

**Historical 2026-12-04 — HTTPS software qualification (superseded MVP).**
The isolated asset-equipped boot provider at 98efb76 linked all eight web assets
(201862 bytes), with 60% nominal app partition remaining and 97377 bytes linker
DIRAM remaining (not free runtime heap). The local sender and synthetic SDK
certificate validation at 073a575 passed 8 and 6 cases respectively. Installed
firmware remains 594a703, outputs and RF locked. No live HTTPS listener, browser
TLS, Shelly readback or runtime resource qualification is established.
The previous plan required operator-present read-only acceptance after explicit flash
approval, fresh port/target and independent load isolation, and local identity,
inventory and credentials. See NATIVE_ADMIN.md and NEXT_CHAT.md. The former
temporary Web Serial panel is retired. No H2/H3 admission, maintenance entry,
switching, IPO apply or ML Active.

**Historical Test Lab evidence 2026-12-03 (not installed now):** firmware a1552f4 (kod opublikowany 465310e), real outputs disabled, ML Shadow. 72/72 wyniki numeryczne zgodne z NumPy, max delta 2.38418579e-7; 281 inferencji/300 s, mean 356 us, max 1090 us, 0 błędów. SCD41 poprawka rearm: host red/green PASS, sprzęt nominalny PASS (bez wymuszenia awarii). SD prefix import + crosscheck 843/843 PASS. Konsolidacja testów cdb2587: 8/8 CTest + 9/9 Python, Stage13 2/2. [Test Lab — zakres, wyniki i ograniczenia](TEST_LAB.md). Shelly historyczny adres niedostępny, brak niezależnego pomiaru wykonania i pełnego replay. H1 PARTIAL, H2/H3 NOT ADMITTED; jakość sterowania ML niezakwalifikowana. Nie powtarzać zaliczonych testów.


CrowPanel: autoryzowany port `/dev/cu.usbserial-130`, fizyczna izolacja odbiorników potwierdzona przez operatora. Historical firmware `2199a75` fake-locked: sprzętowy PASS w zakresie zasobów, normalnych odczytów i zapisu awaryjnego. Native NVS fault/recovery: **SKIPPED — TOOL BLOCK; operator-owned local follow-up**. Nie jest to PASS. H1 pozostaje otwarty; H2/H3 nie są dopuszczone. [Dowody](checkpoints/2026-11-27-bloomml-hardware-progress.md).

**Historical hardware evidence 2026-12-03:** firmware `d10d549` fake-locked na CrowPanel, 180 s + 900 s testy stabilności PASS; SD automatycznie odzyskane po włożeniu, 600 s stabilnego zapisu (historyczne liczniki), następnie 300 s po zwykłym restarcie: ścisła bramka SD i świeżości PASS, 34 zapisy, zero błędów. SCD41 odzyskał pomiar po jednorazowej przerwie. Rozszerzony test 1800 s: 175 poprawnych rekordów, 203 zapisy SD, zero błędów; PASS. H1 nadal PARTIAL; szczegóły i kolejny test: [checkpoint](checkpoints/2026-12-03-bloomml-h1-sd-freshness.md).

Aktualny sprint software M01–M05: **CLOSED_SCOPED**. M06 — **CLOSED_SCOPED** (software host/fake). [Checkpoint](checkpoints/2026-12-03-bloomml-m06-software-integration.md). Kwalifikacja H1 wznowiona, nieukończona; nie ponawiać zakończonych ani zablokowanych prób. [Punkt wznowienia](NEXT_CHAT.md).

## Najnowszy sprint software — bez aktywacji IPO

M05: autonomiczny Rule wieloparametrowy — software CLOSED_SCOPED; [checkpoint M05](checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md). Host 62/62, web 117/117, Python 13, architektura 3/3 i CrowPanel build PASS. Bez zmiany kwalifikacji sprzętowej.

M03: konfigurowalne wejścia IPO — software CLOSED_SCOPED; [checkpoint M03](checkpoints/2026-11-28-bloomml-m03-configurable-inputs.md). Host, web i CrowPanel build PASS na kodzie 4fc585d; alternatywne profile pozostają nieaktywne sprzętowo.

M04: konfigurowalne wyjścia IPO — software CLOSED_SCOPED; [checkpoint M04](checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md). Host 62/62, web 116/116, architektura 3/3, CrowPanel build PASS. Produkcja nadal wyłącznie Mint; nowe role i adaptery tylko software/fake, zero wyjść = jawna odmowa uruchomienia. H2/H3 zamknięte.

M02: separacja portów I/P/O — software CLOSED_SCOPED; szczegóły i dowody w [checkpoint M02](checkpoints/2026-11-28-bloomml-m02-ipo-separation.md). Mint pozostaje konfiguracją referencyjną, fizyczna aktywacja IPO nadal zamknięta.

Naprawy `cf1c434` (web typecheck, HTTP diagnostics POST), `196c305` (96 naruszeń lint przeniesionych do wspólnego `app-chrome`) i `4aadf5f` (świeżość odczytu, timeout 504) zakończone. Web na `196c305`: **114/114 Vitest PASS**, typecheck/lint/build PASS; panel na `4aadf5f`: **135/135 pytest PASS**; host C++/display na `cf1c434`: **PASS**; bazowy IPO CTest na `54c486d`: **3/3 PASS**. Są to wyniki software na Macu, nie fizyczne testy CrowPanel. [Pełny checkpoint](checkpoints/2026-11-07-bloomml-general-repository-repair.md).

## Co naprawdę działa w źródłach

| Warstwa | Stan i granica |
| --- | --- |
| Sterowanie | Deterministyczny **Rule**; ML/MPC wyłącznie Shadow/research |
| Wyjścia | Jedyny normalny właściciel: **OutputSupervisor**; RF433 1 wyciąg, 2 lampa, 3 nawilżacz |
| Bezpieczeństwo | Niezależny TP357 LampSafety: trip ≥28°C; recovery ≤26°C nieprzerwanie przez 10 minut |
| Operator | `/` to offline szkic DeviceProfile v2; walidacja grafu, board readiness, import/eksport; **brak apply do sprzętu** |
| Wejścia | Wspólny rejestr odczytów BLE T/RH i SCD41 T/RH/CO₂, role i priorytety z grafu; DS3231 przez konfigurowalny zegar. Mint na starcie bez zmian; brak dynamicznej rejestracji driverów i aktywacji innych grafów |
| Harmonogram | Jeden `RuntimeScheduleProfileOwner` w RAM dla Rule i lampy; na starcie **wbudowany Mint** |
| NVS IPO | Dwa sloty `gb_ipoprof`, CRC, generation, rollback; boot tylko **odczytuje stan** do diagnostyki |
| Transakcja | `IpoProfileActivationTransaction`: preview → validate → NVS commit → RAM apply → readback/rollback. Produkcyjny `ClosedIpoActivationGate` **zawsze odmawia**; brak wywołania z UI/UART |
| Odczyt statusu | Rozdzielone `ipo_store` / `ipo_profile` / `ipo_readback` / `ipo_activation`. Zapisany NVS ≠ aktywny Mint ≠ fizyczny stan RF |
| E-ink | Native SSD1680 + Clay, jeden framebuffer, asynchroniczny obserwator; przyciski wymagają odrębnej kwalifikacji fizycznej |

Źródło konfiguracji i granice danych: [CONFIGURATION_FLOW.md](CONFIGURATION_FLOW.md); architektura: [ARCHITECTURE.md](ARCHITECTURE.md).

## Zaliczone bramki — nie powtarzać bez zmiany dotyczącego ich kodu

| Test | Wykonanie | Wynik |
| --- | --- | --- |
| Real-input CrowPanel N8R8 + e-ink ESP-IDF build | Mac Local Agent, kod `1a1b3de8` | **PASS**, bin `0xd1e00`; 80% partycji aplikacji wolne |
| Host IPO parser/activation/NVS journal | `make test-ipo`, kod `45f3527` | **3/3 PASS** |
| Produkcyjny `IpoProfileNvsJournal.cpp` z mock NVS fault injection | kod `347bcca` | **1/1 PASS** (zawarte w 3/3) |
| LampSafety, BLE stale → Rule, output lifecycle | kod `347bcca` | **3/3 PASS** |
| IPO board readiness Vitest | wcześniejszy kod `977c48d` | **9/9 PASS** |
| Końcowy przegląd dokumentów i closed gate poprzedniego etapu | kod `c4bf62cf` | **PASS**, czyste repo |

*Ważne:* NVS fault injection używa podmienionego API, **nie fizycznego flash**. Kompilacja ESP-IDF nie dowodzi zachowania czujników ani poprawnego działania na podłączonej płytce. SHA testów i builda są różne. Późniejsze zmiany produkcyjne RF, telemetrii i budżetu stosu mają osobne dowody w checkpoincie sprzętowym z 2026-11-27.

## Otwarte bramki — odroczone, niezaliczone

1. H1: native NVS/recovery — pominięty w tym trybie, oczekuje na lokalną kwalifikację operatora. Nie uznawać za zaliczony.
2. H1: brak/stale/invalid wejść, fizyczne LampSafety trip/recovery, dłuższa stabilność oraz potwierdzenie odbiorników. SD i 30-minutowa stabilność PASS; fizyczna utrata czujników, termika i potwierdzenie RF pozostają otwarte.
3. H2: supervisor-owned quiesce/emergency-lock dopiero po H1.
4. H3: uwierzytelniony kanał preview/activate/status/rollback dopiero po H2.

**Poza tym sprintem:** badawczy MPC ma historycznie **19/22** niezaliczonych trudnych scenariuszy; nie otrzymuje uprawnień do wyjść. Tematy Clay, ML/TimesFM, optymalizacji Maca i rozbudowy driverów nie są aktualnym punktem wznowienia. Historia: [HISTORY.md](HISTORY.md), [CHANGELOG.md](CHANGELOG.md), [research status](simulator/RESEARCH_STATUS.md).

**Dowody:** [finalny checkpoint](checkpoints/2026-11-07-bloomml-documentation-freeze-handoff.md) · [build + NVS matrix](checkpoints/2026-11-07-bloomml-ipo-v2-hardware-qualification-gate.md) · [transakcja IPO](checkpoints/2026-11-07-bloomml-ipo-v2-activation-transaction.md).

**Najnowszy checkpoint:** [nocny handoff](checkpoints/2026-12-03-bloomml-night-handoff.md). Regresja Python 638 PASS, 7 pominiętych, 9 sprzętowych wyłączonych; naprawy host-only opublikowane w d6533c4. Nie dopuszcza to pracy obciążonych wyjść bez nadzoru.

## Local HTTP AP security revision (2026-12-05)

Operator requested open AP by default and optional user-chosen WPA2 password.
The isolated HTTP observer build retains physical output/RF locks. The new
setup_v2 record intentionally supersedes generated setup_v1 credentials once,
without erasing the station profile or other NVS. A corrupt/unavailable v2
record does not silently downgrade to open. Only associated AP clients may
change AP security; open AP is unauthenticated and HTTP is not encrypted.
Set a unique AP password and reconnect before submitting home Wi-Fi credentials.
The System display shows AP password state, not the secret. No change to TLS,
output authority, IPO, or other firmware profiles. Hardware acceptance pending.
