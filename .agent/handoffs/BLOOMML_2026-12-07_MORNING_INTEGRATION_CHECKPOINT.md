# BloomML morning integration checkpoint — 2026-12-07

Source main: 196af9687ff0d0fdeb41c698e768c967c8c13181. No source modifications in this continuation.
H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. Rule authoritative, ML Shadow only, outputs locked unattended, unknown Shelly roles read-only.

## Verified receipts
- la-bloomml-mvp-overnight-integrated-candidate-20261207-v1: done/exit 0, clean. Exact candidate build/h1-mvp-overnight-panel-v1/growbox_ml_controller.bin SHA256 1a75e2bca91ad6820981f98d453561a74a28de49ad919a6baabddf29bd337141, 1795424 bytes, 57% app free, asset manifest 4d530b8f30202072c8e90c06bb272587b27f114373c2becd8cc1443a693ac8bb, eight embedded assets. Partition 4f89f7fc63883cdc9374d1ffb2234981b3d0f198a9ea9ebfa77ca489c51ce46e. Model unchanged. Not flashed.
- Last installed recorded source 217a905e4f5b6353a1874a2b76476dccfecfdb97, image SHA256 73dff13b7e9d3f96c97bfbd57a894935a3c0f5beb8839bbab2c36b010918679b. Local rollback file hashes verified in build task, not new flash readback. Older rollback hashes 438c5e9c676b6c3e1bba8cb9dfee7a46026a51a4f209d416c4b85e2a26d10846 and 9ed79e6cd86cc5e93c7cc47a5d3f75ff31732c6d4379e671850d39aba64c82c5.
- la-bloomml-mvp-phone-acceptance-lan-preflight-20261207-v1: done/exit 0, LAN HTTP GET only, configured/active AP+STA, STA 192.168.0.19, AP 192.168.4.1, AP protection false, setup/config access false on LAN; boot_locked and ML Shadow non-authoritative; RTC valid, advances 3s, host skew 2.345/2.394s, last successful NTP write this boot null. No actual phone association or DHCP evidence.
- la-bloomml-mvp-sntp-observation-preflight-20261207-v1: done/exit 0, monitor 1.9.0 --no-reset available, exact old ELF absent, current incremental ELF belongs to candidate. No device access. RTC/SNTP source unchanged relative to installed revision. Do not use mismatched ELF to decode installed image. No-reset option alone does not establish continuity.

## Remaining gates and blockers
- Current scripts/stage27c_crowpanel.sh explicitly rejects local RF maintenance for operations other than build/configure. Earlier recorded app-only installations used a different procedure. Do not bypass the guard; reconcile supported deployment procedure before flashing candidate. No new flash or automatic actuation.
- NEXT_CHAT top checkpoint calls for operator-present physical checks; no repeated approval for already authorized unchanged lab scope per AGENTS, but do not assume operator presence from automated status polls. Actual phone AP/DHCP/read-only visual acceptance, battery powered-off retention, hourly/reconnect SNTP remain open. No repeated broad suites or new software-only preflights solely to fill time.
- N3 and native NVS tool blocks remain; no retry or bypass.
- Latest checked daemon idle, no workers, last task SNTP preflight, 2026-12-07T07:31:07.980725Z. No new tasks queued by this checkpoint.
