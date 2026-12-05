# BloomML — current handoff (2026-12-05)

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

## Next work: local HTTP panel

The operator superseded the previous HTTPS commissioning direction on
2026-12-05. Reuse the existing native panel assets, cycle snapshot and
station provisioning. Serve the panel and GET /api/v1/status over HTTP
on port 80 using DHCP, on a trusted LAN only. No fixed address, certificate,
password/session or Shelly inventory is required for this observer slice.
The IPO editor remains draft-only. No network output writes or automatic
authority. Wi-Fi credentials remain operator-local and must not enter Git
or task output. Previous HTTPS lab profiles and their guards remain intact.

The isolated HTTP hardware acceptance uses the existing stage27c script:
explicit BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE=1, authorized PORT and
BLOOMML_LOCAL_HTTP_IMAGE_SHA256 from an exact clean-source build receipt.
The script rejects other profiles, wrong ports, dirty source or changed image.
No implicit flash. After accepted installation, run
.venv/bin/python -m tools.local_http_wifi interactively on the Mac.
The helper asks for SSID and hidden WPA2 password, sends the existing private
USB frame, and prints the DHCP panel URL only. Never run this helper through
Local Agent; credentials are RAM-only and need re-entry on reboot. Use only the authorized ESP32-S3 serial port
/dev/cu.usbserial-130; verify exclusive access and physical isolation.
Do not use the historical HTTPS installation plan as a prerequisite.
First physical acceptance: boot, DHCP, browser panel and live status,
loss of connectivity, GET-only API, heap and control tick measurements.
No maintenance entry, relay writes, RF TX, IPO activation or ML Active.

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
