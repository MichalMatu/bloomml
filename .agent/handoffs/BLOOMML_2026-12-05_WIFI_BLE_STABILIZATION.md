# BloomML — Wi-Fi/BLE stabilization checkpoint — 2026-12-05

Status: installed and runtime observation qualified; HOLD for next scope decision. No physical actuator qualification.

## Canonical state
- main and installed application: 81e0c17824deae341e7822df17407428b656e614
- exact image: build/w2-radio-coex-exact-81e0c17/growbox_ml_controller.bin
- image SHA256: f1a4dc230ae54a5e3de4835e4a57fd0668798b6aafc86cafa40949ae9547d11c (1619776 bytes)
- partition SHA256: 4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e
- daemon idle at 2026-12-05T16:22:34Z; clean worktree in final result.
- rollback image ec19e30: build/locked-http-observation-exact-ec19e30/growbox_ml_controller.bin, SHA256 7af5b636e211b5e2f2e2da2fecfd6f8c3ff75225040b78dd20b6b95eb7461db7. Known prior association problem; not preferred for normal operation.
- local HTTP profile, physical outputs fake-locked, rf_ready=0; retain physical isolation. No NVS erase or partition changes.

## Evidence (agent-control .agent/results/)
- la-bloomml-replaced-i2c-hardware-ble-display-audit-20261205-v1.json: sensor module replacement restored I2C functionality. Prior isolated modern and legacy references had timed out.
- la-bloomml-ble-cleanup-install-qualification-20261205-v1.json: TP357 priority in e-ink presentation, fresh paired SCD41 fallback, CO2 from SCD41. Xiaomi external sensor input available; no claim of Xiaomi rendering on physical e-ink.
- la-bloomml-locked-http-observation-install-20261205-v1.json: ec19e30 two-boot qualification, missing startup sample can cause actuator fault latch with unavailable transport; observation remains valid without clearing safety latch or claiming execution.
- la-bloomml-w1-softap-reference-ab-ec19e30-20261205-v1.json: isolated ESP-IDF AP, one association and DHCP assignment; no disconnects, exact restoration.
- la-bloomml-w2-radio-coex-ab-ec19e30-20261205-v1.json: same product with 60 ms BLE scan interval, 30 ms window, radio diagnostics, SDK buffer defaults retained (removed ineffective nested conditional). User confirmed Wi-Fi and HTTP; 1 join/1 assignment/0 leaves; restored baseline as planned. Strong evidence for coexistence hypothesis, not proof of isolated causal parameter.
- la-bloomml-w2-radio-coex-publish-exact-20261205-v1.json: canonical pre-push quality gate pytest/host/IDF/clang-tidy PASS, published only two files, exact build.
- la-bloomml-w2-radio-coex-install-exact-20261205-v1.json: status done, exit 0, W2_EXACT_PUBLISHED_PRODUCT_INSTALLED_RUNTIME_PASS. User confirmed connection after installation. No rollback.

## Final hardware observation
310 s capture, last recorded uptime 304519 ms, single boot_id. 63 SCD41 measurements, 291 RTC reads (290 delta), 16 display refreshes, 34 SD writes, no I2C/SD errors, no panic, 0 loop overruns. All 5 IPO inputs valid in 7 late status snapshots; all settled rows fresh per existing validity flags. Four display PSRAM placements intact.
AP: 1 join, 1 DHCP assignment, 1 leave (reason 8, cause not independently established), 21 observations, AP still up, open channel 1. DRAM settled range 91099–91355 B, last 91135 B; PSRAM settled range 8034372–8039308 B, last 8037592 B. Memory partly recovered after client departure; long-duration leak behavior not proven. io_status=3 safety latch retained, no actuator qualification.

## Next work
Do not repeat passed suites or reflash solely for confirmation. Preserve working firmware. Reconnect/user browsing acceptance and longer observation if needed, then scope AP/STA/AP+STA transitions and persistence separately. Current evidence qualifies open AP and local HTTP, not all three modes, security or multi-client behavior. Physical display appearance not independently confirmed. Do not enable physical outputs or RF. No HTTPS/certificate work in current MVP. Continue FAST FLOW and shared UI conventions.
