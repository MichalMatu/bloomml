# M06 recovered partial software checkpoint

Status: PARTIAL — independent recovered changes qualified; full M06 integration remains open.
Baseline: c1ebbb09e3f16a39dedc253ec1c7a8b5f0a98383
Qualified code: 5bde17116b7bfc494f0f07ab986725cc5857762f

The unpublished November 29 checkout was unavailable on December 2. Five files were reconstructed from immutable task payloads: typed admission parity, actual JSON decoder host test using SDK cJSON, draft status wording, four source priorities and whitespace corrections. The reconstruction has a new commit identity; previous qualification was not reused as current evidence.

Exact-code Local Agent receipts (agent-control):
- la-bloomml-m06-reconstruct-20261202-v1: DONE, clean candidate.
- la-bloomml-m06-recovered-host-20261203-v1: DONE, make test-host 63/63, explicit JSON test PASS, Python 13/13, architecture guards 3/3.
- la-bloomml-m06-recovered-web-build-20261203-v1: DONE, pnpm gate and CrowPanel build PASS. App binary 0xd3e00, 79% partition free; logs truncated, exact web count not independently visible in this receipt.

Remaining: profile-to-Process-to-observer host/fake integration evidence, remaining M06 edge cases and final qualification. M01–M05 remain closed scoped. No physical tests, flash or activation. H1 partial, H2/H3 not admitted, production gate closed. This checkpoint publishes only the independently qualified recovered slice, not M06 acceptance.
