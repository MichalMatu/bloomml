# BloomML — C4 hardware and active-profile continuation (2026-12-12)

**2026-12-13 — owner Output follow-up, scoped software candidate.** Installed baseline main@9f3285105bd5abb2cc2a124e112f5f0b175685fc remains the last accepted locked build. Input displays configured devices only; discovery stays in Add sensor. Output draft supports three exact RF433 presets and custom frame fields, and private Shelly IPv4/channel addresses, with duplicate RF frame checks. Fresh Shelly readings are associated only with an exact requested address already verified by the immutable diagnostic allowlist; unbound, stale and disconnected observations are not assigned to a draft device. Host tests qualify per-endpoint held manual intents, explicit return to AUTO, lifecycle-generation revocation, actual resolver thermal envelope and dwell suppression. The held API is not exposed through production HTTP. See control-branch results bloomml-owner-output-r01-r02-presets-20261213-v1, bloomml-owner-output-addresses-20261213-v1, bloomml-owner-output-meter-binding-20261213-v2 and bloomml-owner-output-manual-arbitration-20261213-v2. **Partial, not full owner acceptance:** custom RF settings and new Shelly IPs are draft data, not admitted physical adapters; arbitrary new Shelly commissioning, active profile application, authenticated owner command ingress, full independent safety constraints for manual semantic roles, live actuation and ML authority are outstanding. No fake ON/OFF/AUTO/MANUAL controls, no raw transport bypass, no physical NVS writes. Rule authoritative, ML Shadow, IPO CLOSED, H1 PARTIAL, H2/H3 NOT ADMITTED. Next: exact software publication, reconcile and locked UI candidate qualification, then an explicitly scoped real output admission stage; never remove existing safeguards merely to expose controls.

**2026-12-13 — native MVP owner review correction candidate.** Installed baseline ff28ac6f6b79f88e13c3f03855f89ce4e5579204: 16/16 quality gates, 36/36 actual browser pages, guarded app-only installation PASS. [Prior acceptance checkpoint](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_NATIVE_MVP_U1_U5_ACCEPTANCE.md). Owner found intermittent history 503 on refresh, redundant Dashboard link, CO2 target selector and empty output cards. New candidate: BloomML is the single home link; scoped target editor vertical, optional CO2 value maps to existing v2 fields; discovered sensors separate from draft; configured outputs only, service evidence in Diagnostics; periodic bounded SD cache with automatic retries, retained charts and labeled axes. [Focused regression](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-mvp-ux-owner-review-regression-20261213-v2.json) and [remaining QA/compile](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-mvp-ux-owner-review-remaining-qa-20261213-v1.json) PASS in their scoped checks. Development image 1737552 B, not admitted. Next: exact publication, reconcile, exact locked build, guarded app-only installation with verified current rollback, targeted live history reload/reentry and owner review. Temperature and humidity setpoints remain required by v2; no false optionality. Rule authoritative, ML Shadow, IPO CLOSED, H1 PARTIAL, H2/H3 NOT ADMITTED. No physical actuation or NVS authority change.

**2026-12-12 — C3d offline execution CLOSED_SCOPED / QUALIFICATION HOLD.** C2 published at main@769c7c772cf52dc13039783bc8d48a6b8d6d2764. C3a–C3c research retained; C3d 216/216 DEV episodes, 33/33 focused tests, host scalar FP32 parity PASS; none of three candidates passes all DEV gates. Targeted intermediate duty, objective and cadence experiments did not resolve the joint energy/tracking/switching criteria. T-only stays locked without RH; no FINAL, hardware or UX changes. See [C3d closeout](simulator/C3D_OFFLINE_QUALIFICATION.md). Research publication verified; see [CURRENT_STATUS.md](CURRENT_STATUS.md) and the [terminal post-reconcile receipt](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c3d-post-reconcile-check-20261212-v1.json). Rule authoritative, ML Shadow.

Reverify live HEAD, Local Agent terminal result and local worktree. Do not repeat C0–C3c or C3d completed experiments. Preserve 78 unpublished UX paths. Current recovery bundle: build/c3d-closeout-20261212-v1/c3-research-recovery.tar.gz SHA256 f2bb29d94d0975b0a48693348d61f61db5aa854acddb2f3af33505e290cb9887. Q1 exact-source publication verified and scope accepted; Q2 not started. P1 CLOSED_SCOPED and coordinator accepted; [final verification](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-p1-final-verification-20261212-v1.json). C4 assigned; [A preflight](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c4-a-preflight-20261212-v1.json) PASS with 78 UX hashes, retained image/rollback and observation hashes, serial-node metadata. Next: targeted H1 gaps, then H2/H3 software readiness and admitted physical gates in order. No repeat of nominal soaks or P1; no NVS tool-block bypass. See [P1/C4 boundary](P1_BACKEND_INTEGRATION.md). Do not repeat already accepted checks without source/scope/config/toolchain changes. No FINAL, ML Active, unauthorized actuation, gate relaxation or UX changes. Bounded locked-board work only under AGENTS.md; H2/H3 admission requires applicable authorization. See AGENTS.md, ML_FIRST_CONTRACT.md and PROJECT_ROADMAP.md.

C4 offline H2/H3 repairs passed focused tests (5+3 suites and two negative controls). See CURRENT_STATUS for receipts. After exact publication and workspace reconciliation, prepare the locked local HTTP hardware candidate with exact rollback; address H1 gaps without repeating nominal stability or bypassing NVS restrictions. T-only safety dependency analysis remains open.

C4 observer published and workspace reconciled at 7f6b9cc; locked deployed image remains a4186e1. See CURRENT_STATUS for exact image/rollback, results and POWERON reset evidence. Reuse host fault/thermal tests; physical H1 gaps remain, no serial probing or new actuation pending safe admission. H2/H3 closed. Audit existing telemetry correlation/meaning before any further changes; no parallel logger, no new UX, no C5/C6, no NVS tool workaround.

C4 telemetry execution evidence and seven-endpoint capacity fixes pass focused tests; see CURRENT_STATUS. Finish exact publication and reconciliation, then close safe offline scope with physical qualification explicitly pending if remaining stimuli/independent observations cannot be obtained. Do not equate transport completion or logged applied values with physical state. No repeated nominal soaks or serial probing.

C4 supervisor resumed independent offline work. New H2/H3 corrections and owner-side API pass focused tests; see CURRENT_STATUS and exact publication receipt. The active runtime still uses immutable Mint equipment and input bindings; do not claim flexible graph activation or production HTTP authentication. Reuse existing neutral compiler; no second configuration format/owner. Preserve closed gate and physical interlocks. Physical follow-up needs actual USB/power setup and independent H1 evidence; native NVS remains operator-owned. No C5, Q2, C3 research or UX changes.

C4 neutral draft V3 and rollback evidence pass focused tests; see CURRENT_STATUS and publication receipt. Stored-only, existing journal and compiler, no physical write or production transport. Older firmware cannot decode V3, so native rollback compatibility must be qualified before physical use. Continue only missing safety/activation work: distinguish deliberate absence of RH from loss of required measurement, keep independent thermal and output interlocks, do not claim T-only physical operation. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO CLOSED, Rule authoritative and ML Shadow. Preserve 78 UX paths.

## Historical C2 handoff (superseded)

# BloomML — C2 execution closeout / coordinator handoff (2026-12-11)

C0/C1 CLOSED_SCOPED, coordinator accepted. C2 CLOSED_SCOPED (offline execution),
awaiting coordinator review and explicit publication approval. C3 NOT STARTED.
Read [C2 checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md), AGENTS.md, ML_FIRST_CONTRACT.md,
CURRENT_STATUS.md, PROJECT_ROADMAP.md, ARCHITECTURE.md, CONFIGURATION_FLOW.md,
AUDIT_STATUS.md and MODEL_PIPELINE.md.

Verified base main `256be11aa0b9e5b08908004b52a7f095edbceb53`. Reverify live HEAD, Local Agent
terminal results and worktree hashes before any further work. C2 product files
and documentation remain local; 78 prior UX paths byte-identical and unpublished.
No C2 publication/commit/staging authorized. Coordinator decides whether to
publish the exact C2 scope via the standard gate, separately from UX, and
whether to assign C3.

C2: 8192 deterministic matrix cases, 81/81 host + 9/9 display/Clay,
92/92 Python, architecture and CrowPanel build PASS. The initial matrix
oracle error was corrected without policy changes. Exact legacy Mint
wire/admission and independent safety retained. No native neutral profile
persistence/activation, hardware qualification, ML Active, objective/learning
qualification or C3 work. See checkpoint for files and terminal receipts.

Frozen: Rule authoritative, ML Shadow only, H1 PARTIAL, H2/H3 NOT ADMITTED,
IPO activation CLOSED, native NVS operator-owned; no flash or physical interaction.
Use canonical Local Agent binding 815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5,
GitHub Connector + Local Agent only; no Codex, Work or Actions. No destructive
cleanup or new product branch. No C3 without separate coordinator assignment.

Previous execution handoff:
https://github.com/MichalMatu/bloomml/blob/256be11aa0b9e5b08908004b52a7f095edbceb53/docs/NEXT_CHAT.md
