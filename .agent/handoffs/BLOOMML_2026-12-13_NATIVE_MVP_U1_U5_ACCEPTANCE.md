# BloomML — native MVP U1–U5 scoped technical acceptance (2026-12-13)

Status: **CLOSED_SCOPED / DEPLOY PASS / LIVE UI PASS — owner UX acceptance pending.**
This control-plane checkpoint supersedes the pending U1–U5 release/install/acceptance statements in docs/CURRENT_STATUS.md and docs/NEXT_CHAT.md at the installed source. It does not reopen research or physical activation gates.

## Exact release
- GitHub main and managed worktree: ff28ac6f6b79f88e13c3f03855f89ce4e5579204; clean, 52 changed paths reconciled, original sources backed up.
- Installed firmware image SHA256: 21ffab8469eaa97b766be1055e2358abe80ba8e6366549992c227aeb04f6188c (1,737,008 B; app partition 4,194,304 B).
- Frontend source SHA256: 0dd8e5982870e553fd1b69533f182412a7d0d1ba530f8694614eb5eeaf296a4d.
- WWW manifest SHA256: 89f6af09baa4dba9cf8a5f3ec5ed0b49ef58813338dc89f96d14a343d89fb8ba; 8/8 assets, 240,398 packed bytes.
- Rollback: source 2a81a4140fd881bcc495504b86551151eb5c23c4; SHA256 5816b515ef631b832449e14852fd0148aab87d8cc1b1917ada41f024a053b2d4.
- Guarded application-only install, exact registered chip and baseline, partition and image verification. Boot 000000003dc9332a remained unchanged through acceptance.
- ESP http://192.168.0.19/ ; local http://localhost:5174/native-admin.html . Both same frontend source.
- Quality Gate 16/16; 273/273 frontend, 866 Python PASS / 7 SKIP, 78/78 host CTest, 9/9 display, 3 ESP-IDF builds, Stage28D RF/binary suites and clang-tidy PASS. 36/36 offline layout (desktop/mobile, light/dark). 36/36 actual browser pages across two hosts and two viewports. No blocked operations.

## Scope delivered and verified
- Dashboard: measurements and editable browser-draft goals (temperature, RH/VPD, CO2, day/night), no separate Targets/Profile screen. Draft explicitly not applied. 
- Input: empty new inventory, role-based draft configuration; actual available observations, semantic sensor reading provenance retained.
- Output: empty new inventory; role-first supported draft routes, no manual process wiring; read-only actual observations separate from draft, no inference of physical state.
- Processing: live controller goals, capability/goal diagnostics and ML Shadow vs Rule comparison; no manual process assembly in native UI.
- Safety: live reported controller lock/interventions and fixed thermal limit information; separate thermal interlock readback not available.
- Datalogger: bounded recent SD page from existing logger, no extra logger or database, 7 actual sensor charts, raw NDJSON export byte-for-byte identical to live response, current session. Four live cases: 21–26 samples / 26–30 records / 13,794–16,343 B; pending mailbox response retried without blocking control. No historical target fields or previous-session archive.
- Network, Diagnostics, Settings: existing network/readback, release identity match, backup/import/export/reset/persistence and malformed import rejection. Settings browser-only changes tested in isolated contexts, not NVS.
- Live dashboard measured 19.4°C, 27% RH, CO2 833–836 ppm; readings matched live telemetry. No physical output execution demonstrated.

## Evidence
All receipts immutable on agent-control; local artifacts under the managed checkout /Users/michal/agent-workspace/repos/bloomml/work/build/.
- [U5 offline integration](../results/bloomml-mvp-ux-u5-integrated-browser-docs-20261213-v1.json)
- [Publication and 16 gates](../results/bloomml-mvp-ux-u5-exact-publication-20261213-v2.json) receipt SHA256 1d317c48a06036da203128c3dbfe87ba428486bde3fd9a839dcededc3f4a5b59.
- [Host reconciliation](https://github.com/MichalMatu/local-agent/blob/agent-control/.agent/hosts/macbook-michal/supervisor/cfea4cc3-b54c-4b6d-b9a6-758d12733e98/task-results/bloomml-mvp-ux-u5-host-reconcile-20261213-v1.json)
- [Locked candidate](../results/bloomml-mvp-ux-u5-locked-candidate-20261213-v1.json)
- [Guarded install](../results/bloomml-mvp-ux-u5-guarded-install-20261213-v1.json) receipt SHA256 ab30c6b6c4c9d6eebf03bdd097f456715998e0b54c5494b52ad4cbf0897341b9.
- [Live 32 passing pages + 4 outdated Settings marker failures](../results/bloomml-mvp-ux-u5-live-browser-20261213-v1.json) receipt SHA256 abd516d7612bb91c646d03408fa3930be0af1ff019405a74ed2a10e5995d4ada.
- [Targeted Settings completion and combined 36/36](../results/bloomml-mvp-ux-u5-live-settings-reconcile-20261213-v1.json) receipt SHA256 b4d9a63c803840eaf5834d0745d0fcc086478ef6eb635ef7f3db01b99607d48b.
- 32 screenshot PNG paths/hashes plus four NDJSON exports in build/bloomml-mvp-ux-u5-live-browser-20261213-v1/receipt.json; 4 Settings screenshot paths/hashes in build/bloomml-mvp-ux-u5-live-settings-reconcile-20261213-v1/receipt.json. Original failed marker was "Draft profile"; actual current label "Configuration backup". No code change, reflash or repetition of 32 successful pages.
- Screenshots retained locally; not bulk-uploaded to git. Owner can inspect both panels directly. Technical tests verify layout and behavior, not subjective owner approval.

## Boundaries and next owner step
Rule authoritative, ML Shadow only, independent Safety, OutputSupervisor sole normal physical execution owner, boot_locked; IPO CLOSED, H1 PARTIAL, H2/H3 NOT ADMITTED. No physical activation, V3 NVS write, C3/Q2/C5 work. Configuration remains draft only, no fake Apply. Current fixed Mint firmware mapping is not a general equipment activation mechanism. Heater and a temperature-only physical thermostat are not qualified; existing RH dependency must be resolved separately, not bypassed. Historical target comparison unsupported by actual v3 records. No assertion of full ML Active MVP.
Next: owner opens current Dashboard, Datalogger, Input, Output, Processing and Settings and accepts UX or specifies one coherent correction. If accepted, separately authorize the staged equipment/activation work: inventory and exact sensor bindings, confirm actual isolated output identities and loads (heater/fan), qualify sensor dependencies and safe Rule scenario, then humidifier interactions; physical gates and ML authority remain separate. Do not start new experiments or repeat passing gates merely to close this checkpoint. The installed source remains exact; update main documentation's pending state in the next normal authorized source change, with this handoff as latest authoritative acceptance evidence.
