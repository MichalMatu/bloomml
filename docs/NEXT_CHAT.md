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

## Next work: isolated native read-only acceptance

Before any flash obtain explicit operator-present approval, exact designated
ESP32-S3 and exclusive authorized /dev/cu.usbserial-130 (fresh enumeration),
independently secure physical loads, select private IPv4 and exact Shelly
inventory, trusted certificate and local hidden password. Never use port 10
or substitute 1120 without explicit authorization. Do not collect secrets
through chat, Git, agent receipts or task logs. Ordinary boot remains without
native admin authority. Use the existing local bootstrap sender, not the
retired temporary Web Serial UI. If approval/identity/isolation is missing,
continue only independent safe software work or report the blocked gate.

Acceptance: boot provisioning, Wi-Fi association, browser-trusted HTTPS,
login/status, read-only Shelly identity and relay evidence, rejected Set,
heap/stack and cycle/TLS/login timing. No maintenance entry, relay writes,
RF TX, IPO activation or ML Active. Do not repeat successful unrelated gates.
See [NATIVE_ADMIN.md](NATIVE_ADMIN.md) for the exact contract.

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
