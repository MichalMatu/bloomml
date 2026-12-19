# BloomML — native MVP owner UX correction checkpoint — 2026-12-13

**CLOSED_SCOPED / DEPLOY PASS / LIVE ACCEPTANCE PASS — owner visual acceptance pending.**
Supersedes the pending installation/live-check statements for this candidate in main docs/CURRENT_STATUS.md and docs/NEXT_CHAT.md. Prior U1–U5 checkpoint remains historical.

## Exact release
- main and managed worktree: 9f3285105bd5abb2cc2a124e112f5f0b175685fc, clean.
- Firmware SHA256: f7ec7147bfb33c4e6c8f56220207b433794dc4f5f891b8255497c57826678972; 1737552 bytes / 4194304.
- Frontend source SHA256: d92bd47389d3d744a5a4b5e4c5b7a8ad30d9cf23ed9195085a5a0ce3ed44ca33.
- WWW manifest: 206f0e76d8a857bebbcf8447c49e85708764e207d83f29e0e98db4a13d09a881; 8 assets, 241193 bytes.
- Installed boot: 00000000d335d75b, unchanged throughout live acceptance.
- Rollback: ff28ac6f6b79f88e13c3f03855f89ce4e5579204; image 21ffab8469eaa97b766be1055e2358abe80ba8e6366549992c227aeb04f6188c.
- Localhost http://localhost:5174/native-admin.html and ESP http://192.168.0.19/ verified.
- Quality gate 16/16 PASS; frontend 274/274, pytest 866 PASS + 7 skipped, host 78/78, display 9/9, IDF 3/3, architecture/documentation/clang-tidy/Stage28D PASS. Scoped offline layout 36/36.
- Rule authoritative, ML Shadow, boot_locked; no physical actuation, NVS writes, authority change, or new physical admission. IPO CLOSED; H1 PARTIAL; H2/H3 NOT ADMITTED.

## Owner UX correction scope
BloomML brand sole Dashboard navigation, no redundant Overview link; vertical scoped CO2 numeric field, blank maps to disabled/zero in existing v2 contract; detected sensor cards distinguished from draft; configured outputs only, service evidence/RF in Diagnostics; common spinner, bounded periodic SD cache, retained charts on refresh, automatic retry/update, numeric axes/minimum span. Temperature/RH targets remain required by v2; optionality beyond CO2 and physical profile application are not implemented. Existing runtime/safety limitations remain. No claim of ML active authority or temperature-only physical thermostat qualification.

## Live acceptance
4/4 host/viewport configurations; 16/16 initial entry/reentry/reload loads; 24/24 HTTP 200, zero 503. All four manual refresh/retained chart, automatic advance of SD sample uptime and byte-exact NDJSON export checks PASS. Seven charts each load. Load seconds:
- ESP desktop: 0.16, 0.15, 0.15, 0.40.
- ESP mobile: 0.66, 0.64, 0.67, 0.67.
- localhost desktop: 0.43, 0.17, 0.41, 0.17.
- localhost mobile: 0.76, 0.78, 0.71, 0.69.
24 screenshot hashes recorded; no blocked requests or errors in qualified cases. v1 measured transient sheet animation; v2 verified settled geometry with identical clipping assertion and retained passed ESP desktop evidence. No product change or reinstall for that test issue. Bounded campaign evidence, not proof of indefinite reliability.

## Durable evidence (agent-control)
- .agent/results/bloomml-mvp-ux-owner-review-regression-20261213-v2.json
- .agent/results/bloomml-mvp-ux-owner-review-remaining-qa-20261213-v1.json
- .agent/results/bloomml-mvp-ux-owner-review-publication-20261213-v1.json (receipt e73f4c23a72dc4445c1e96c54a4a222d40589a425b5cae90baa0ad2730fe0b88)
- Host reconcile receipt 44fa149712ce67cdc7de8fbe9fca48070953bbf3b7c98a4e06eb805e3a341a12; 16/16 original files backed up and exact published paths verified.
- .agent/results/bloomml-mvp-ux-owner-review-locked-candidate-20261213-v1.json (receipt 24ad36345fe579be93f050f98b3a3c59e1ebf0be6cc9fb78182965e9afe2a93f)
- .agent/results/bloomml-mvp-ux-owner-review-guarded-install-20261213-v1.json (receipt cd47ce0850626eb17ee05b0467d3a3fdbb76132b8fc5f657ea899d63630ffebf)
- .agent/results/bloomml-mvp-ux-owner-review-live-acceptance-20261213-v2.json (combined receipt 1424ff3459e13ff3e9fd9b1817ee1a415afb53100d6de330d2445512e60ff63f; v1 evidence incorporated).
- Local Agent IDLE last observed 2026-12-13T12:09:48.686816+00:00.

## Next action
Owner visually reviews updated panel. No further routine QA, build, reinstall, or physical stage now. Owner selects next scope after feedback. If approved, plan minimal control scenario separately (temperature sensor + heater/fan, then humidifier) with explicit capability and safety gates; current v2 required RH and physical admission are unresolved, no hardware activation implied. FAST FLOW, 80/20, no repeated passed campaigns.
