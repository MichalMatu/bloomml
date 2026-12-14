# Native controller administration

**Current owner scope (2026-12-14):** [Production Unlock directive](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md). Normal product is the device-served HTTP panel on a trusted local network; the desktop bridge is optional development tooling, not required UX. Authenticated neutral RAM Apply and single Shelly physical owner control have passed, actual trusted-local browser Apply passed. The direct panel path is being simplified using the same signed owner service and physical enrollment, no separate execution path. No claim of MITM protection on HTTP, no credential in network responses. Final acceptance requires actual device-served Add/Apply, MANUAL/AUTO/ON/OFF and real readback. Earlier locked/draft-only/loopback-only milestones below are historical evidence.


## 2026-12-13 — native MVP operator flow (candidate)

Overview: Dashboard and Datalogger. Configuration: Input and Output. Control: Processing and Safety. System: Network, Diagnostics and Settings. The dashboard edits shared browser draft day/night temperature, RH or VPD, optional CO₂ and schedule; observed values are not proof of applied targets. New/reset drafts start empty; existing imported or persisted profiles are preserved. Native output role selection derives supported existing catalog links on new mappings. Incompatible imported legacy role changes are rejected without mutating the graph; explicitly remove/re-add if desired. Planned processes and drivers remain unqualified. The separate legacy editor is retained.

Processing uses current firmware targets, capability flags and Rule/ML Shadow diagnostic masks, not fabricated learning or execution state. Output observations without verified physical identity stay separate from draft cards. Safety reports actual lock and current intervention evidence, not independent confirmation of fail-safe execution.

Datalogger reads GET /api/v1/history/recent only. The existing SD logger worker services one coalesced request after persistence, with a 16 KiB optional PSRAM page, non-waiting HTTP mailbox, complete NDJSON records and session/backend invalidation. The local development bridge allows the same bounded read-only NDJSON response. No arbitrary path, storage write, second logger, separate DB or new task. Recent current-session samples only; range filters the loaded records, and export returns that bounded page. No full prior-session archive, no interpolated gaps or assumed wall-clock validity. C4 candidate adds optional cl=[fresh, consumed T, target enabled, active target T, Rule heater, ML heater] to the existing v3 sample; older records without cl retain missing values. Existing ml, c and ek fields retain decision/command evidence, not physical measurements. Actual controller temperature and active target history are available only in samples with valid cl flags. Dashboard shows active goal separately from editable draft, with navigation to the same owner Apply and independent output observations. No additional logger, owner session, or output authority. Hardware SD latency and actual readings require live acceptance.

Settings owns backup/import/export/reset; the single browser draft may be empty without changing the strict hardware admission contract. No Apply endpoint, NVS or output authority is added. Exact release gate and live acceptance remain pending; see CURRENT_STATUS.

Target operator flow: Input / Targets / Output and one adaptive ML owner. See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Current administration and older receipts are evidence, not target UX or new authority.


**Current MVP decision (2026-12-10):** local HTTP on port 80, no HTTPS or cloud
bootstrap. The installed isolated panel serves the existing UI, status and
read-only Shelly observations. AP/STA/AP+STA, optional AP password, network
configuration admitted only through the supported AP path, and internet-time
configuration are implemented. The functional MVP and TL08 are CLOSED_SCOPED.
Remaining physical network transitions and rollback tests are deferred by the
operator; visual acceptance and H1 qualification remain open. No output authority,
IPO activation or arbitrary RPC. See [CURRENT_STATUS.md](CURRENT_STATUS.md)
and [NEXT_CHAT.md](NEXT_CHAT.md) for the current installed image, verified scope,
and next action. The prior HTTPS/A0–A2 plans and receipts below are historical
unless explicitly reopened; their existing compile-only guards remain unchanged.

Stabilization is CLOSED_SCOPED. The retained 90% BLE firmware passed the latest bounded integrated read-only test. Current UX source includes accumulated Shelly kWh formatting; it has not been embedded in a new firmware image. Further UX paused pending [ML-first backend convergence](ML_FIRST_CONTRACT.md); preserve preview; no repeat of blocked N3/IPO or BLE UI work. Historical sections are evidence, not active plans.

## Native admin release synchronization — 2026-12-12

The accepted React/shadcn sidebar (Dashboard, Input, Processing, Output, Safety,
Network, Diagnostics, Profile) is the same native entry for the local Vite
preview and the embedded ESP32 panel. Preserve its shared theme and layout.
The existing Diagnostics page shows the firmware Git SHA, panel and controller
frontend source fingerprints, package manifest SHA-256, and source match status.
The read-only GET /api/v1/release uses the existing HTTP listener and preview
allowlist, with no additional control authority. Unavailable identity is not a
match. Fingerprints include current tracked and non-ignored web inputs; restart
or reload the development preview when needed.

Build a fresh isolated native admin dist from the exact clean candidate, then
package it with the existing packager and explicit --verify-source. A stale
dist is rejected; the release installer independently checks the candidate
source fingerprint and embedded package identities. The rollback package may
predate this metadata. Do not copy a previous firmware's WWW package into a new
candidate. Preserve the existing eight-resource inventory and byte budgets.

Offline evidence: [baseline](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-native-admin-sync-baseline-20261212-v1.json),
[browser triage](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-native-admin-sync-browser-triage-20261212-v1.json),
[dashboard correction](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-native-admin-sync-dashboard-repair-20261212-v2.json),
[release identity](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-native-admin-sync-provenance-repair-20261212-v1.json).
Baseline 100 targeted frontend tests, six browser scenarios, 32 layout cells;
release identity 24 targeted frontend tests, 18 Python tests, real old bundle
rejected, desktop/mobile diagnostics and 32 layout cells passed. This is
software evidence only. Exact publication, app-only firmware admission and
live desktop/mobile acceptance remain separate gates. H1 PARTIAL, H2/H3 NOT
ADMITTED, IPO CLOSED, Rule authoritative and ML Shadow; no physical output or
V3 NVS write authority is added.

## Local development preview with real readings — 2026-12-09

The current MVP layout is accepted as a basis for further development. To develop
without flashing ESP32 for each UI change, use the native Vite entry and the
optional development-only read-only bridge. In the Mac's terminal, from the
repository web directory:

```sh
BLOOMML_CONTROLLER_URL=http://192.168.0.19 pnpm exec vite --config vite.native-admin.config.ts --host 127.0.0.1 --port 5174 --strictPort
```

Replace the example address with the explicitly confirmed controller LAN IP if
it changes. Alternatively set BLOOMML_CONTROLLER_URL in the ignored
web/.env.development.local (configured locally on the development Mac). Open
http://localhost:5174/native-admin.html and keep the terminal running. An
existing operator-owned server should not be stopped by agent tasks. Local
Agent rejects leaked detached processes; do not attempt to bypass that guard.

The bridge forwards only GET status, Shelly, network and scan readback requests
to the configured private IPv4 HTTP origin. It checks loopback callers and
local host/origin, rejects writes and unknown API paths, does not forward
credentials or follow redirects, bounds response size and timeout, and removes
network setup/configuration authority in the preview. The production embedded
bundle is unchanged; this is not a new firmware listener or control owner.
If the controller is unreachable, measurements must remain unavailable.
The development preview does not qualify network writes, manual RF operation,
physical output state or continuous sensor freshness. See CURRENT_STATUS.md
for the exact source and actual browser receipt.

## Historical UX 2.0 source layout — 2026-12-08 (not target flow)

Native admin now composes the official shadcn dashboard-style sidebar, mobile Sheet, Tabs and AlertDialog with the existing Nova primitives. Dashboard shows climate readings and process/device evidence; Sockets owns detailed Shelly and output evidence, with manual RF lab controls separate. IPO is a six-tab draft-only editor; Network uses responsive cards. The existing API, authorization, safety gates and shared theme remain unchanged. See CURRENT_STATUS for offline qualification and package provenance. Source UX is not installed firmware; visual acceptance remains open.

## Product and ownership

One operator application, served by the ESP32-S3 itself, with one versioned
same-origin API. Reuse the existing IPO editor and application UI primitives
where suitable. Keep research pages and heavy 3D assets outside the embedded
bundle. Do not introduce a second profile format or climate scheduler.

- RuntimeWifiStation owns station networking; do not start a second event loop.
- A focused runtime/admin module owns HTTP server lifecycle, bounded request
  handling, authentication, and static assets. Composition owns lifetime;
  transport handlers do not own climate state or actuators.
- The control task publishes bounded immutable status snapshots to a
  synchronized mailbox. HTTP handlers only copy snapshots and queue typed,
  bounded requests. No blocking network calls on the climate/safety tick.
- Existing Shelly codec, worker, identity checks and probe state machine remain
  reusable. Do not expose generic RPC forwarding or accept arbitrary URLs.
- OutputSupervisor remains the sole normal configured-output owner. Maintenance
  is explicitly isolated. The closed IPO activation gate remains closed.

## Implementation order

A0: Remove Web Serial Sockets route, browser transport, temporary UI and its
tests, and the serial Shelly probe integration. Preserve all independent
transport and safety tests. Keep the existing private one-shot Wi-Fi bootstrap
until its replacement is qualified; this is not an operator panel or runtime
control channel. Do not remove developer diagnostics used by H1.

A1: Design a fixed-size read-only status DTO and snapshot publisher; host-test
validity, freshness, concurrency, generation and boot identity. Freeze API v1
and memory/latency budgets. No network listener yet.

A2: Add ESP-IDF HTTP server owner with explicit start/stop on station state,
bounded handlers, exact route/method allowlist, no redirects, no CORS, no
arbitrary path traversal, no control endpoints. First qualify minimal health
response and embedded static assets. No secrets or detailed telemetry exposed
before authenticated access is available. Protect administration with a
unique operator-established credential and authenticated encrypted transport;
do not send passwords or bearer tokens over plain HTTP. Plan trust bootstrap
and session/CSRF/replay controls before enabling protected routes. No default
shared password, Internet exposure, or unauthenticated writes.

A3: Native admin UI with system status, sensor readings and age, automation
lock, sockets/transport truth, SD health, network settings and existing IPO
draft/readiness. Use one navigation and same-origin API. Embed only the
small production assets. Version API and assets together, test flash/RAM
budget and SPA routing. No physical apply.

A4: Connect read-only Shelly diagnostics through the native API and current
worker; identify each explicitly configured device/channel. Qualify actual
network response, failures, BLE coexistence, SD, loop latency, stack and heap.
A Wi-Fi association alone is not proof of working Shelly transport. Preserve
failed probe evidence and do not infer a cause.

A5: Replace transitional USB Wi-Fi entry with an explicit secure local
commissioning/recovery flow (operator-present provisioning, no logged or
public credentials, no default password). No automatic output authority.
Define persistence, recovery and credential erasure before removing the
last bootstrap. No unsupervised NVS mutation.

A6: Only after separate hardware, authentication, independent safety and
quiescence gates, connect existing supervisor maintenance/activation owners
to authenticated typed API commands. No H2/H3 bypass, no direct relay writes
from HTTP handlers, no automatic rearm.

Each slice has a focused host/target qualification and exact-source checkpoint.
Avoid unnecessary full builds or flashing. The old firmware backup was waived;
do not retry it. All new code, docs and UI copy are English.

## Evidence at the transition

The operator reported the ESP32 joined the LAN. The subsequent read-only
probe via the existing browser was requested but returned Failed
(receipt la-bloomml-operator-connected-shelly-probe-20261203-v1).
This does not qualify ESP32-to-Shelly HTTP. Do not retry the discarded
browser technique, reset the board, flash, or change network credentials as
part of A0. The installed read-only firmware remains locked.

## Operator-approved MVP sequence and scoped architecture reaudit

Baseline: `e6c55bc906d2537feddb953630147063d5c1314e`, 2026-12-03.
A0 is integrated on main; the exact candidate passed 117 web tests and the
mandatory pre-push quality gate. The installed application is still the earlier
read-only firmware 594a703. A1 has not been implemented. This is a source review
of the named boundaries, not a fresh hardware or full-repository test run.

### Reuse and gaps

| Existing owner / evidence | Decision and missing integration |
| --- | --- |
| ClimateApplication, ClimateInputAdapter, ClimateControlLoop | Preserve IPO. Capture the input actually consumed by the control tick, with input-sampled truth. Do not sample hardware twice for the API. |
| RealInputRuntimeCoordinator, ClimateRuntimeDecision | Publish observer data after execution reconciliation; no policy or network I/O in the publisher. |
| TelemetryReporter, Stage27TelemetrySnapshot, Stage27TelemetryLogger | Reuse semantic projections and storage health. Reporter currently takes diagnostic sensor samples every ten control ticks; these are not necessarily the exact input used by the decision. Preserve existing log schema and cadence. Do not expose the raw log struct as the API. |
| OutputExecutionTelemetrySnapshot, OutputStateStore | Preserve requested/resolved/attempted/transport/independent physical states and timestamps; do not infer physical ON or OFF from a successful transport. |
| IpoProfileReadback, IpoProfileActivationTransaction | Reuse stored/active readback and transaction. Preview state is mutable and requires serialization. Production gate remains closed; current hardware admission is fixed Mint, not arbitrary v2 equipment. |
| RuntimeWifiProvisioningTask, RuntimeWifiStation | Reuse one station/event loop. Current one-shot RAM-only provisioning has no reconnect/teardown contract; qualify failure recovery and credential handling before a persistent admin product. |
| ShellyRpcCodec, ShellyReadOnlyHttp, ShellyReadOnlyMailbox, ShellyReadOnlyWorker, ShellyReadOnlyProbe | Keep codec, bounded read-only exchange and correlation. A0 removed serial routing, not these modules. Probe is one channel per boot, worker is firmware-long, each worker has 8192-byte stack and 8192-byte response buffer. Do not instantiate six permanent workers by default. Design reusable bounded sequential scheduling and drain before multi-channel support. |
| OutputSupervisor, maintenance asynchronous adapter | Maintenance fake async seam exists; normal synchronous send/result lifecycle still needs a qualified completion contract for Shelly writes. Do not add a separate controller or equate queued with completed. |
| web/src/pages/ipo-setup-page.tsx, web/src/domain/ipo-*, app-router.tsx | Reuse editor, schema, catalog and UI primitives. Editor has 645 lines; extract only seams needed for API and embedded build. Vite base is /bloomml/; research routes are lazy but still part of the build graph. Separate embedded entry/asset manifest excludes research and 3D without duplicating domain code. |
| web/src/domain/ipo-board-readiness.ts | Existing offline fixed-board estimate and applyEnabled:false are deliberately conservative. Runtime-reported capability and firmware validation become authoritative; preserve offline mode and test shared fixtures. |
| Test Lab and existing host/target gates | Extend existing synthetic and replay matrices. Native inference parity is scoped PASS, not quality of control. Full real replay, independent feedback, H1 fault/thermal, native NVS, H2/H3 remain open. |

### Execution order (supersedes the order of A3/A4 above)

1. R0: finish scoped architecture audit before feature work. Confirm exact
   source, runtime data owners, firmware partition and RAM budgets, test seams
   and existing qualification receipts. No broad refactor. This review is
   the initial boundary inventory; remaining checks are part of A1 preflight.
2. A1/A2: read-only API. First a bounded immutable snapshot with boot identity,
   generation, capture time, explicit validity/age, exact control input and
   decision, supervisor execution truth, storage/network and profile health.
   Reuse existing measurement and output semantics. Host-test freshness,
   invalid values, concurrent readers, boot/generation and bounded encoding.
   Freeze a versioned wire contract, not C++ memory layout. Then qualify
   a minimal ESP-IDF server lifecycle and secure authenticated detailed
   status on a locked target; no mutation endpoints. No credentials in
   plaintext HTTP, logs, repository or tasks. Measure size, stack, internal
   heap and tick latency instead of inventing an available budget.
3. A4: Shelly read-only vertical slice before the full operator UI. Diagnose
   the reported failed probe using explicit device binding and structured,
   redacted failure classes (association, connection, HTTP, identity,
   parsing, deadline). Verify one Gen3 channel first, then all six channels
   on the existing two Gen3 plugs and Gen4 strip, with a bounded reusable
   worker, network-loss/reconnect/drain tests, BLE freshness, SD and latency.
   No physical switching. Later supervised maintenance writes and async
   supervisor integration depend on separate physical and safety gates.
4. A3: embed the existing IPO editor plus live status and socket diagnostics.
   One operator navigation, production-only build target, shared schema/UI.
   Keep the desktop research build intact. Test asset size against actual
   partition, local root routing, loading/error/stale UI, existing drafts,
   and API compatibility. No physical apply.
5. A5/A6: secure local commissioning and configuration/automation through
   the existing profile transaction and OutputSupervisor. Separate draft,
   preview, stored, active and physical evidence. H1/H2/H3, native NVS and
   independent safety qualification are prerequisites to actual activation.
   Rule remains authoritative and ML stays Shadow.
6. Final acceptance: exact-source host/synthetic and browser regressions,
   targeted real hardware fault matrix, long soak under Wi-Fi/BLE/SD load,
   independent load evidence and recovery; reuse Test Lab. ML control
   quality remains a separate evaluation, not an MVP prerequisite.

### Delivery discipline

Only main for source/docs/tests, agent-control only for immutable task/results.
One writing task at a time; pin fresh main and verify daemon state. Complete,
test, publish and verify remote main before the next slice. Local candidate
and terminal DONE alone are not integration evidence. Preserve mandatory
quality hooks with realistic execution budgets; no forced push, no new
development branch, no repeat of the waived old firmware backup. Avoid
unnecessary flash/build repetitions, but run affected regression and required
gates. Record exact SHA and scope (host, compile, native, physical) in each
checkpoint. Blocked hardware does not prevent independent software design.
No physical authority is granted by this plan.

## A1 preflight — resource evidence and observer semantics

Source reviewed at 3301257532c2e9cfb88c56e14bcfaafd2dcc8d4f.
The current CrowPanel N8R8 defaults specify 8 MiB flash and 8 MiB PSRAM.
The Stage27C factory application partition is 0x400000 bytes (4 MiB),
not the full flash. The previously installed locked network candidate
594a703 is 1,429,120 bytes, leaving 2,765,184 bytes of nominal space
within that factory partition (65.9%). This arithmetic is not a budget for
new web assets: current linked size, alignment, TLS, reserve and growth
must be measured before admission. Do not change the partition table.
The configured main-task stack is 16 KiB. The existing Shelly read worker
allocates an 8 KiB task stack and has an 8 KiB response buffer. The earlier
TL07 inference-only live capture reported minimum internal heap 197,656
bytes; this is a different firmware/profile and cannot establish the
current Wi-Fi/TLS headroom. The network profile disables secret-bearing
coredumps. Preserve that effective SDK configuration. No new resource
measurements, native build or hardware access were performed here.

### Proposed read-only contract review (not implemented)

| Data group | Authoritative source | Required distinction |
| --- | --- | --- |
| Cycle identity | Monotonic time, boot identity and producer sequence | Reboot and missing/stale snapshots must be distinguishable |
| Control input | ClimateControlLoop input after sample/default and previous-execution preparation | Sample success versus fallback; validity and measurement age; no second sensor read |
| Decision | ClimateRuntimeDecision after execution reconciliation; ClimateLoopResult | Whether process actually ran, Rule request, Shadow proposal and actual execution known mask; a default decision in a latched fault is not a new inference |
| Outputs | OutputExecutionTelemetrySnapshot plus observation timestamps from OutputStateStore | Requested, resolved, transport attempt/result, last successful command and physical observation are distinct; stale readback is not live |
| Health | Existing Stage27StorageStatus, Wi-Fi station owner and IPO readback | Mounted is not recently writing; Wi-Fi association is not a verified Shelly exchange; stored is not active |

The current output telemetry projection omits physical observation and
last-attempt timestamps even though OutputStateStore retains them.
Preserve the existing telemetry v2 schema; derive the additional API
age fields from the same authoritative store on the owning task.
The coordinator currently builds this projection every ten ticks.
Do not present it as a new per-second observation unless it was
actually rebuilt. If projection construction fails, publish unavailable,
not an empty successful list. Keep old data marked with its own capture
time; use canonical measurementStatus and saturating age arithmetic.
Do not expose raw C++ layout, default enum ordinals or non-finite floats
on the wire. Unknown values must remain unknown, not zero.

Acceptance checklist for the next software slice: deterministic fake
input/decision identity including missing input and fault-latched no-step;
all seven bounded output slots and unknown physical evidence; stale,
clock regression and boot transitions; concurrent observer reads;
no additional hardware sampling, I/O, allocation or network calls in
the control tick. Existing command/output behavior must remain identical.
Choose the actual byte/latency limits after measuring the selected DTO
on host and target, not by guessing headroom. No network listener,
profile mutation or physical output authorization in A1.

## A1 implementation checkpoint — 2026-12-04

- Draft schema: eight Python contract cases passed at 1635c2e.
- Captured measurement projection and control-step observation: focused host
  tests passed; the caller receives the exact input supplied to the process.
- Cycle snapshot mailbox and decision projection: host concurrency/freshness
  tests passed; host snapshot size was 320 bytes before supervisor evidence.
- Runtime wiring: exact-source CrowPanel production build at eac7659 passed,
  binary 0xd4cb0 bytes within a 0x400000-byte application partition. No flash.
  This is the production CrowPanel build, not the previously installed
  Wi-Fi/Shelly diagnostic profile; size comparison is not a network budget.
- Next: capture supervisor evidence in the same generation, then bounded
  output truth and health projections and wire encoding. Target lock latency,
  stack margin, network profile, complete API and hardware remain unqualified.
  No listener, mutation, physical authority or ML authority is added.

## A1 software qualification — 2026-12-04

Exact source: `12480881309182b6fe45535297643b5cd3b304bb`. Terminal receipt:
`la-bloomml-native-a1-software-gate-20261204-v1`, done, exit 0.
The ordered command chain completed formatting, the unskipped mandatory
quality gate (architecture, non-hardware Python, host C++, display,
clang-tidy and IDF builds), actual generated JSON validation, and an
additional locked Shelly-read-only network profile build. The receipt
retains only the last 60,000 output characters; do not infer individual
test counts from the truncated log. Working tree and diff were empty.
The locked network application binary was 0x1368b0 (1271984 bytes);
the 0x400000-byte partition had 0x2c9750 (2922320 bytes) nominal free.
The host cycle snapshot is 952 bytes, mailbox 1024 bytes. The JSON
encoder uses a caller-owned buffer; a seven-endpoint representative
fixture passed the draft schema and exact-capacity/overflow checks.

This is software qualification, not target execution or a final budget.
The serializer is host exercised; the server and its TLS/asset overhead
are not yet linked and measured. Target critical-section time, stack
margin, internal heap, worst-case full wire length and cross-field
contract checks remain open. No flash, live probe, credentials,
output activation or ML authority occurred. Keep the schema draft until
those checks are resolved.

## A2 initial lifecycle design (offline, no listener)

- One composition-owned server lifetime; the existing station remains
  sole event-loop and network owner. The network callback only reports
  readiness. Never start, stop, allocate or serialize on the control tick
  or inside the station event callback.
- Begin with a portable, deterministic lifecycle policy, independently
  tested: disabled, stopped, starting, running, stopping and failed.
  A distinct readiness/enable generation identifies each admitted
  attempt. A failed start must not spin; a new explicit admission or
  station lifecycle transition is required. A late start completion after
  loss of eligibility must transition to stop, never to admitted serving.
  Stop/failure outcomes must not pretend the listener has disappeared.
- The initial route contract permits exactly GET /healthz with a constant,
  non-identifying liveness response. No detailed status, assets, version
  strings, IP addresses, device IDs or configuration without a verified
  encrypted authenticated session. Exact matching, no wildcard or
  redirect, query strings not accepted in this initial contract.
- No production listener is enabled by the portable policy. Native
  adapter admission additionally requires explicit build/profile enable,
  resource measurement and reviewed trust bootstrap. Start/stop,
  disconnect, stale completion and start/stop failure tests precede
  native integration. Authentication and TLS trust bootstrap must be
  designed before exposing any detailed status. No default credential.

A2 implementation must not block completion of A1 resource and
wire-contract checks. No change to physical-output or commissioning gates.

## A1/A2 follow-up evidence — 2026-12-04

- Portable server lifecycle, coherent station readiness/generation, health
  request admission and fake server owner integration passed focused tests.
  Wi-Fi changes compiled in the locked network profile at c4490ef.
- The uninstantiated ESP-IDF 5.5.4 health adapter compiled at 1ba0389
  (receipt la-bloomml-native-http-compile-check-20261204-v1), including
  architecture 5/5. Its object was compiled but is not instantiated; linked
  binary size 0x136920 does not establish the running server overhead.
  SDK stop waits for thread termination and has no hard deadline; do not
  run it on the control tick. Only a constant health response is designed.
- Actual generated status fixtures validated against the draft schema:
  3017 bytes representative, 5573 bytes fully populated synthetic stress
  case (a40974a, receipt la-bloomml-native-status-full-wire-check-20261204-v1).
  Both exact capacity and overflow cases passed. The formatting-only diff
  was applied at e1bce19. The 8192-byte test buffer is a candidate upper
  budget, not proof of mathematical maximum or available device memory.
- A separate offline snapshot-read boundary checks freshness before and
  after encoding and clears unsuccessful responses. Host qualification
  pending. No new HTTP route or access to sensitive status is enabled.

Next: finish read-boundary qualification and review authenticated TLS trust
bootstrap, then qualify actual server footprint and runtime latency with
outputs locked. Do not equate compile-only evidence with native acceptance.

## A2 protected access design — candidate, 2026-12-04

Status read boundary host qualification passed at 6f36664
(receipt la-bloomml-native-status-read-check-20261204-v1);
formatting-only correction b02b4e0. No listener or credentials.

The product is a browser-based local administration application, not an
Internet service. Keep the public health experiment isolated from the
protected HTTPS listener. The latter must not downgrade to HTTP, serve
a login form over HTTP, or expose status if TLS/authentication fails.

Trust bootstrap requires an operator-present ceremony. Compare two
supported deployment options before implementing credential persistence:
(a) browser client certificates (mutual TLS, potentially simple for one
operator but requires certificate import/renewal on each client);
(b) unique operator password over validated HTTPS with a bounded session
owner (easier everyday browser use, additional password/session lifecycle).
Use the SDK TLS stack rather than a new cryptographic implementation.
A device-specific server identity must be verified by the browser against
an explicitly trusted certificate/issuer and matching DNS name or IP SAN.
Do not rely on ignoring certificate warnings, TOFU from the network alone,
a fleet-wide private key, or a hard-coded password.

Offline development may use generated disposable test identities, never
the real operator's private credentials. Real identity issuance, trust
installation, persistence, erasure and recovery require a separate
commissioning review. No secrets in source, tasks, receipts, logs, or
crash dumps. Keep private-key material alive for exactly the required
SDK lifetime. No production NVS changes in this stage.

A protected read must require authenticated transport, valid operator
identity, current station/server admission, exact route/method, bounded
request and fresh snapshot. Failure returns no detailed evidence. No
wildcard routing, redirects, cross-origin API access, or mutation.
The status reader is independent of authentication and cannot establish
identity on its own. Authentication and lifecycle callbacks must not
touch the control tick. Any future state-changing route needs a separate
authorization, CSRF/replay, and physical safety review.

Next offline preflight: inspect the installed ESP-IDF HTTPS component,
TLS client-auth options, certificate/context lifetime and start/stop
failure behavior; verify compile-time resource configuration. Then choose
the minimal design compatible with browser use and measure actual linked
and native resource overhead. No activation of either listener and no
change to hardware authority in this preflight.

### HTTPS preflight evidence and next admission boundary

Receipt la-bloomml-native-https-preflight-20261204-v1, source b91de3a,
done with exit 0. Formatting and architecture passed. Installed
ESP-IDF 5.5.4 provides esp_https_server, explicit secure transport mode,
server certificate/key and client trust CA inputs, optional-auth setting,
handshake timeout, and blocking stop. The SDK copies certificate and key
buffers into its context. Its normal cleanup frees the copied key; the
inspected source does not establish explicit zeroization. Do not claim
secure erasure or lifetime isolation from this observation. The effective
locked network configuration has TLS 1.2, 16384/4096-byte TLS input/output
content limits, ten lwIP sockets and disabled coredumps. HTTPS server
enablement was not present in the inspected configuration.

Use mutual TLS as the initial **offline lab candidate**, because it can
exercise verified client authentication without first introducing password
storage, login or session machinery. This is not a permanent UX or
commissioning decision. The operator's normal browser experience and
certificate import/recovery remain to be qualified. The trust set must
authorize only explicitly enrolled lab/operator identities (dedicated
client trust, never the general public root store). Establish server
identity trust separately. No optional client auth, insecure fallback,
session tickets or production credential ingestion in this slice.

Before adding a native HTTPS adapter, verify exact effective client
verification mode in the installed ESP-TLS/mbedTLS implementation,
including certificate validity checks and time source. Existing schedule
RTC logic is not evidence that the SDK wall clock is initialized.
A trusted wall clock, expiry, replacement/revocation and identity
generation must be defined before enabling the protected listener.
If time or identity is unqualified, remain closed; do not disable
certificate checks to get a connection. Measure the actual memory costs
in a separate compile profile and then on locked hardware. The compiled
plain health adapter remains uninstantiated, and no new listener starts.

### Certificate verification preflight — 2026-12-04

Receipt la-bloomml-native-mtls-verification-preflight-20261204-v1,
done with exit 0 at d021bc0. The installed ESP-TLS server calls
set_ca_cert for a non-null client CA; that function configures
MBEDTLS_SSL_VERIFY_REQUIRED. Optional client auth is disabled in the
existing sdkconfig. The SDK permits partially parsed CA chains, so
the future identity owner must independently validate the complete
enrollment material. Existing CONFIG_MBEDTLS_HAVE_TIME_DATE is off:
certificate expiry and not-before checks are not effective there.
No settimeofday, clock_settime or SNTP initialization was found
under src/lib in the scoped search. The DS3231 source already supplies
validated UTC samples to its owning application; that is not proof of
an initialized or trustworthy TLS wall clock.

A separate compile-only profile enables certificate date verification
and the HTTPS server component, rejects optional client verification,
and requires the locked network profile and a separate build directory.
Effective sdkconfig and configuration qualification are pending. It
does not instantiate a server, install a certificate or set the clock.
The existing RTC owner must remain the only hardware sampling owner.
Clock qualification must use explicit operator-confirmed trust and
freshness, reject rollback/loss of validity, and never rely on arbitrary
network time or bypass certificate validity. Actual trust bootstrap and
native timing/memory remain open.

### Clock evidence boundary

The isolated HTTPS profile configured successfully at ad9fb0a
(receipt la-bloomml-native-https-profile-check-20261204-v1), including
mandatory date verification, disabled optional client authentication and
disabled crash capture. ClockTrust's host policy test passed at f02efe2
(receipt la-bloomml-native-clock-trust-check-20261204-v1); the exact
formatting-only correction was applied at fb5d4de.

The existing configured RTC sample is copied into the internal cycle
snapshot, without another I2C transaction, clock write, or public wire
field. Invalid samples replace prior evidence. Snapshot age is measured
from cycle start, conservatively. This is observation, not security
clock authorization. A future trust consumer must process validity
loss and generation gaps fail closed (or use an explicitly qualified
loss latch), and independently validate the operator-confirmed reference.
No TLS listener, SDK wall-clock setting or clock trust activation exists.

### A1/A2 checkpoint and A4 offline diagnostic work

RTC evidence capture passed host tests, formatting and architecture at
4cdb622 (receipt la-bloomml-native-rtc-evidence-check-20261204-v1);
host snapshot/mailbox 968/1040 bytes. The offline clock consumer passed
gap, invalid intermediate sample, staleness and boot-change tests at
a23d475 (receipt la-bloomml-native-clock-evidence-continuity-check-20261204-v1).
No system clock change or listener is enabled. Operator trust bootstrap,
actual TLS resource/clock qualification and protected route remain open.
Do not spend the hardware-independent sprint on additional speculative
authentication layers; proceed with A4 read-only transport diagnostics.

The earlier native Shelly probe failed without a reason. The HTTP
adapter now has a redacted detailed outcome in addition to its compatible
boolean interface. It distinguishes request rejection/setup, client init,
transport failure, HTTP rejection/authorization, oversized/incomplete
body, cleanup and invalid RPC reply. This classification is at the HTTP
layer only and is not yet surfaced through the worker/console. No address,
response body or credential is included in diagnostic results; no
additional request, scan, retry, write or hardware access is authorized.
Host fake-client qualification is pending. Actual device identity, Wi-Fi
coexistence and all six channel readbacks remain separate native gates.

### A4 software checkpoint — 2026-12-04

- HTTP diagnostic classification: host fake-client PASS at 800f825,
  receipt la-bloomml-shelly-http-diagnostics-check-20261204-v2.
- Asynchronous diagnostic propagation: host contract and architecture
  PASS at a1adc06, receipt la-bloomml-shelly-worker-diagnostics-check-20261204-v1.
- Probe failure phase: host PASS at 73fe05b, formatting correction 40dde4e.
- Shared worker/allowlist: two host targets PASS at 2a5c1e6,
  formatting-only corrections through b80a155.
- Sequential diagnostic pass: host PASS at af37440, formatting-only
  corrections through 868aaf8. Tests cover six explicit channels,
  twelve read-only RPCs on the success path, individual failure,
  deadline abort and Wi-Fi generation change. No automatic retries.

The production worker specialization is explicitly compiled but not
instantiated. The firmware remains locked; no console probe is restored,
no addresses are enrolled and no network request or relay action occurs.
The latest-value result must be consumed by its single owner and
freshness/readiness checked before any API projection. Plain HTTP identity
claims are not cryptographic device authentication. The worker's socket
timeout is not a hard end-to-end deadline; cancellation cannot guarantee
interruption of an already running SDK call. Native compile evidence,
actual device readbacks, memory and loop/BLE/SD coexistence remain open.

The native locked-profile compilation passed at 403bbc3 (receipt
la-bloomml-shelly-diagnostic-native-build-20261204-v1, exit 0).
App image 0x136990 bytes, 70% nominal app partition free. The actual
worker specialization compiled; the linker can discard unreferenced
code, so this is not a live memory-budget measurement. No flash.
The new owner-side readResult returns a value copy and invalidates
completed readbacks against the supplied current Wi-Fi generation and
monotonic age even between ticks. It is not a cross-task mailbox or
authorization gate; read and tick must remain on one owner, with current
clock/readiness obtained at projection time. Qualification pending.

The read-time freshness tests, formatting and architecture passed at
df0997f (receipt la-bloomml-shelly-diagnostic-read-freshness-check-20261204-v1).
A4 remains software-qualified only; native device acceptance is open.

### A3 offline web entry

The separate native-admin.html / vite.native-admin.config.ts entry builds
to web/dist-native-admin and uses the existing IPO editor with research
navigation hidden, rather than a second configuration engine. Status
shows explicitly unavailable device data. No fetch, server, credentials,
firmware packaging, activation or write API is added. The existing public
configurator remains unchanged by default. Offline build, size audit,
browser UX and schema-driven status projection remain pending. A live
panel remains gated on authenticated native transport and hardware
readback; do not treat this preview as a working device connection.

### A3 offline build checkpoint

Receipt la-bloomml-native-admin-web-preview-check-20261204-v3 passed
TypeScript, ESLint, 13/13 UI consistency tests and the isolated production
build at fe37998. The preceding v2 receipt passed 116/117 web tests;
its sole catalog mismatch was fixed and requalified in v3.
The first isolated build emitted 364.25 kB JS (114.47 kB gzip),
48.78 kB CSS (9.40 kB gzip) and five font files, but Vite also
copied unrelated research public assets (5,440 KiB directory usage).
The isolated config now disables public-directory copying. Verify
the resulting artifact allowlist and exact size before considering
firmware embedding. This is offline preview evidence only; no
device API, firmware asset deployment or native browser acceptance.

The isolated asset audit passed at 6a57209 (receipt
la-bloomml-native-admin-asset-isolation-check-20261204-v1).
Exactly eight files: HTML, one JS bundle, one stylesheet and five fonts.
Raw total 489880 bytes; deterministic gzip for HTML/JS/CSS and unchanged
WOFF2 totals 199037 bytes. No research public assets remain. These
are candidate packaged sizes, not linked firmware or RAM measurements.
Browser qualification must use the existing preview on loopback only,
with no device endpoints, and verify offline labels, draft preservation
across navigation and absence of external requests.

The isolated Chrome smoke passed at f9c1ace (receipt
la-bloomml-native-admin-browser-smoke-20261204-v2) at 1440x900 and
390x844, including draft preservation and no device/external requests.
Playwright's bundled Chromium was missing; installed Chrome used a
fresh headless context. A benign favicon 404 is removed in the entry.
The presentation projection now has a typed evidence subset and
synthetic tests; it is not a full wire decoder or admission boundary.
The preview still supplies null only. Live transport and schema freeze
are open; no demo measurement is presented as actual hardware evidence.

The typed status projection, TypeScript, lint and 17 focused web tests
passed at 551ffec (receipt la-bloomml-native-status-view-check-20261204-v1).
The isolated preview built successfully. No live API exists.

Offline packaging is owned by tools/native_admin_assets.py, independent
of the ESP-IDF composition. It accepts only the native entry and bounded
JS/CSS/WOFF2 assets, rejects unexpected files and symlinks, and emits a
deterministic payload manifest with MIME type, encoding, lengths and SHA256.
The provisional compressed payload cap is 256 KiB (excluding manifest);
the raw cap is 1 MiB. The package is not yet a firmware image or a route
allowlist, and it is not automatically deployed. Actual linkage, flash
placement, authenticated asset serving, and native memory remain gated.

Packaging qualification passed at f6f818a (receipt
la-bloomml-native-admin-package-check-20261204-v1): seven Python tests,
Ruff, and byte-identical packages from the existing 551ffec web build.
Eight payloads total 491517 raw bytes and 199804 packed bytes, within
the provisional 262144-byte cap (manifest excluded). This is not a
linked image or RAM measurement. A loopback-only browser smoke of the
actual compressed payloads is the next offline gate. It must not be
interpreted as a production listener or TLS admission test.

The packaged browser smoke passed at 65858c7 (receipt
la-bloomml-native-admin-packed-browser-check-20261204-v1): desktop
1440x900 and mobile 390x844, actual gzip HTML/JS/CSS and WOFF2
served from a loopback-only manifest fixture, draft preserved,
no external/device requests, no page errors or HTTP failures.
A3 offline preview and packaging are qualified. Do not equate this
with native serving or a complete status/configuration integration.

### Next integration boundary — consolidate before hardware

The remaining useful software gate is the actual ESP-IDF HTTPS
compile-only profile build (previously configured, not built).
Use the existing dedicated locked profile; do not activate listeners,
embed credentials, flash, or re-run already passed unrelated tests.
No further speculative presentation/diagnostic layers are needed
before selecting the commissioning path.

Operator-present integration is still necessary:
1. Agree on the local browser trust/bootstrap UX (mTLS lab candidate
   versus browser-trusted device identity and unique local login).
   No default passwords, certificate-warning bypass or plaintext secrets.
2. Specify the explicit read-only Shelly target inventory and confirm
   the isolated, outputs-locked hardware test window. Do not copy
   Wi-Fi credentials or real private keys into GitHub tasks or receipts.
3. Implement and qualify the protected native owner/route, complete
   wire validation and asset embedding on the selected trust path;
   only then approve an exact locked firmware image for installation.
4. Measure native heap/stack/cycle latency, BLE/SD coexistence and real
   Shelly readings, then qualify browser status and configuration.
   Profile activation and physical output admission remain separate.

Existing gates and build-only guards remain in force. A1 software
status, A2 lifecycle/clock and A4 read-only diagnostics are not
evidence of a working protected service or physical output readiness.

### Consolidated software checkpoint — 2026-12-04

The locked HTTPS compile-only build passed at aa76afc (receipt
la-bloomml-native-https-compile-gate-20261204-v1, exit 0, clean tree).
ESP32-S3 application 0x136990 bytes; nominal 70% of the 4 MiB app
partition free. No HTTPS owner is instantiated, so the linked size
does not measure active TLS resource cost. No flash or hardware action.

A0 cleanup complete; A1 read-only snapshot software qualified, wire
freeze and native resource gate open; A2 lifecycle/clock and compile-only
profiles qualified, trust/bootstrap and protected serving open; A4
read-only Shelly diagnostics software qualified, native readback open;
A3 offline panel/packaging qualified, native embedding/serving open.
No new physical authority or API activation. H1 partial, H2/H3 not
admitted, ML Shadow only. Resume at trust/bootstrap selection and
explicit operator-present hardware integration, not another offline
UI prototype. Recommended product direction is browser-trusted device
identity with unique local login; mTLS remains a lab alternative.
Neither is approved or implemented as a live service yet.

### Operator decision — HTTPS with local password (2026-12-04)

The operator selected HTTPS over mTLS and emphasized simplicity and
low resource usage. Product direction: browser-trusted device identity,
one unique local administrator password, no client certificates, cloud,
account system or multi-user roles. Keep the existing mTLS compile-only
profile as historical lab evidence, not the selected login design.
Use a minimal bounded authentication owner, protected credential storage,
rate-limited verification, and fail-closed admission. Certificate trust
bootstrap and the exact authentication/session mechanism still require
qualification; never bypass browser certificate warnings or use plain HTTP
for credentials. TLS memory and latency must be measured, not inferred
from the compile-only image. No hardware installation or output authority
is granted by this design selection.

The local login timing policy passed its focused host test at 814f8f7
and repository formatting/architecture at e6e540d (receipts
la-bloomml-local-login-policy-check-20261204-v1 and
la-bloomml-local-login-format-check-20261204-v2). One session, absolute
30-minute lifetime, provisional 2-second minimum attempt interval,
revoked on admission change or monotonic regression. No token owner yet.
SDK symbol preflight la-bloomml-password-crypto-symbol-check-20261204-v1
confirmed the linked-library availability of PBKDF2, constant-time
comparison and explicit zeroization. The compile-only verifier uses
versioned PBKDF2-HMAC-SHA256 with a 16-byte salt, 32-byte digest and
provisional 600000 iterations, bounded 16–64 byte password input.
No enrollment/default password, persistence, route, or runtime owner
is added. Measure KDF latency and task scheduling on native hardware
before enabling this policy; no lowering the cost merely to pass a build.

The SDK password verifier compiled successfully at aa132d8 (receipt
la-bloomml-local-password-verifier-compile-check-20261204-v2, exit 0).
Formatting and architecture passed; ESP32-S3 object existence verified.
App size remains 0x136990, 70% nominal app partition free; the unreferenced
verifier may be removed by the linker. The build does not prove password
verification behavior, active TLS cost, or native KDF latency. No flash.
Next qualify the exact verifier against an independent synthetic
PBKDF2 vector using the SDK's portable crypto library on the host;
do not generate or store real credentials in the repository.

Host verifier behavior passed at 22a9f71 (receipt
la-bloomml-local-password-host-vector-check-20261204-v2) against a
public synthetic vector using the SDK portable mbedcrypto library.
The first host link exposed missing C linkage for mbedtls_ct_memcmp;
the corrected source passed host linking, assertions, formatting and
architecture. The earlier ESP32 compile did not prove this link path
because the verifier was unreferenced. The same vector is retained in
the optional host CMake test (explicit host include/archive paths).
Requalification of the retained test is pending. Native KDF latency,
credential storage, session token owner, protected HTTPS serving and
hardware admission remain open.

The retained SDK password regression passed at 95bfefa (1/1);
formatting and architecture closed at 7500ac5. The serialized
single-session owner passed its portable lifecycle test at 2e278a8
and formatting/architecture at d2592c5. It checks admission before
and after verification and token comparison, rejects failed or repeated
token generation, and revokes sessions on expiry or admission change.
The new SDK-backed crypto adapter delegates password verification,
constant-time token comparison and zeroization to the existing SDK
primitives. It requires a separately qualified entropy source and
immutable enrolled record; neither is installed. No listener or
physical authority. Host composition and native compilation pending.

### Local authentication platform boundary — 2026-12-04

Host SDK-backed session composition passed at 05e2821 (receipt
la-bloomml-local-session-crypto-check-20261204-v1, 1/1 plus formatting
and architecture). The test uses synthetic entropy, not device RNG.
Platform preflight la-bloomml-local-auth-platform-preflight-20261204-v1
confirmed ESP-IDF 5.5.4 esp_fill_random requires an active Wi-Fi/Bluetooth
entropy source (or another separately qualified source). IP-ready alone
is not an entropy proof; the protected service owner must establish and
maintain the source's native lifecycle and fail closed on loss.

The effective compile profile has NVS encryption, flash encryption and
secure boot disabled, and crash capture disabled. The partition layout
has no dedicated NVS key partition. This is build evidence, not an eFuse
or installed-device inspection. Do not write real credentials or TLS
private keys into unencrypted NVS, SD, source or task receipts. No eFuse,
partition, bootloader or device security changes are admitted.

Continue with an isolated, volatile lab authentication design only:
operator-present trusted certificate/credential bootstrap remains
unimplemented; no durable login across reboot, no production claim.
Production persistence requires a separately reviewed storage/trust
design and explicit operator approval before irreversible provisioning.
Continue software work on protected request boundaries and native
compile checks without any physical operation or listener activation.

### MVP priority — socket identification (2026-12-04)

Operator direction: stop expanding authentication architecture. Retain
one local HTTPS login and the existing qualified safety boundaries.
The immediate product task is a single sockets view for identifying
physical devices: ON, OFF, optional identify sequence, operator name,
and mapping to a climate role only after identification. Include the
two Shelly Gen3 units, Gen4 channels and configured 433 MHz sockets;
the physical inventory must not be limited to climate-role capacity.
Do not invent discovered devices or addresses.

Shelly: reuse the existing RPC codec, maintenance adapter, and status
readback; show device-reported relay state (not independent proof of
load). RF433: transmission completion means signal sent; an optional
receiver may observe the matching RF signal, not the socket state.
No receiver is required for basic manual switching. User-observed
identification is separate from protocol evidence. No automatic
actuation, no role apply, no raw network/RF forwarding.

First extend the existing maintenance owner to accept configured endpoint
IDs rather than require a climate-role choice; retain its existing
safety and lifecycle checks. This is a base for physical identification,
not proof of a working native socket panel. The separate pre-assignment
inventory and native Shelly write transport remain open. No real
switching or firmware installation in this software-only change.

The endpoint-based maintenance change at 4477e6b passed both focused
host suites, formatting and architecture (receipt
la-bloomml-socket-identification-base-check-20261204-v1). Next reuse one
ShellyMaintenanceAdapter and one transaction/token sequence for all
six Shelly channels, rather than duplicate workers and transactions.
RF433 stays on the existing maintenance transport. The physical socket
inventory must remain separate from assigned climate roles. The current
adapter requires a real RPC port, and its four-request transaction
needs a measured service cadence: the existing 1-second control tick
and 5-second transaction budget cannot be assumed sufficient for eight
separate poll phases. Native write dispatch and timing must be qualified
before any operator test; do not activate automatic outputs.

The shared six-channel Shelly maintenance adapter passed its focused
host suite, formatting and architecture at 36c42c3. The native panel
now opens a single socket identification view. Its proposed same-origin
contract is GET /api/v1/sockets -> {sockets:[...]}, POST to the same
route with {id,action:"set",state:"on"|"off"} or
{id,action:"rename",name}. Successful responses return the current
inventory (not optimistic state); failed/uncertain operations clear the
view until an explicit refresh. IDs are physical identities, not roles.
Each entry carries id, name, transport, switch_ready, reported_state,
last_command and signal (RF only). The view does not invent discovered
devices or run automatic requests. Backend serving and real switching
are still unimplemented; do not treat the view as native acceptance.

The native socket screen passed 16/16 focused Vitest checks,
typecheck/lint and isolated bundle build at eb6e705. The shared
Shelly network worker now exposes an explicit maintenance RPC port
using the existing single mailbox and HTTP buffer. Read-only remains
the default; a request cannot promote a configured meter to actuator.
Cancelled queued work is suppressed and cancelled in-flight results
are discarded only after drain. An in-flight operation cannot be
undone. The maintenance port is not instantiated or started; no
device changes. Test the mock HTTP/mailbox and compile the native
port before wiring it to the existing maintenance owner.

The shared maintenance network path passed host tests at 55e4bdf and
the isolated ESP32-S3 build at f09ce1b (70% nominal app partition free).
No native port instance, real RPC, flash or relay operation was performed.
The socket API now owns a bounded physical inventory (32 sockets, independent
of climate role count), name edits in RAM and one pending typed request.
POST set returns accepted/pending, not a claim of execution. A completion
from the maintenance owner must match the request and actual transport
evidence. RF completion remains signal-only; Shelly must report the
requested relay state. No runtime owner or native handler is attached yet.
The API uses existing cJSON outside the control hot path and a provisional
16 KiB response buffer. Names are limited to 64 bytes and are not
persisted; actual device inventory and owner wiring remain the next step.

### Integration reaudit and scheduling constraint — 2026-12-04

Exact source 44134fd4d066c68371fa342906e383ed05285e9e passed the
reaudit receipt la-bloomml-native-admin-reaudit-20261204-v1: 25 selected
host suites, 15 Python, 124 web tests, typecheck, lint, formatting,
architecture, offline packaging (201138 bytes) and locked HTTPS
compile-only firmware (70% nominal app partition free). No native
runtime admission or fresh physical evidence. The log was truncated
but terminal exit 0 and the clean checkout were recorded.

Two integration constraints remain:
- SocketApi permits 32 physical inventory records; OutputMaintenanceControl
  validates the seven-endpoint active policy and state store. Do not equate
  inventory size with command authority or expand climate role capacity.
  Design a bounded commissioning binding seam within the existing
  maintenance ownership and safety/quiescence admission. Unassigned
  endpoints remain unready until explicitly admitted. No second automation
  controller, bypass transport, or duplicate mutable inventory.
- ShellyMaintenanceAdapter requires four dispatch/receive pairs with
  a separate owner-authorized poll between phases. The real runtime
  coordinator calls maintenance tick once per nominal 1000 ms control
  loop (plus processing time); the RPC transaction expires at 5000 ms.
  Even immediate simulated network replies cannot complete that schedule.
  The Set may already have been dispatched when the deadline expires.
  A new characterization test records this risk; its result is pending.
  Design a bounded faster maintenance service cadence or another
  explicitly reviewed deadline contract, preserving safety checks at
  each dispatch, generation revocation, drain and unknown-state semantics.
  Do not simply extend a deadline to conceal stale authorization or
  increase the sensor/ML cycle frequency. Qualify against virtual time
  and fake transport before target connection. Live resource and
  latency measurements remain operator-present gates.

No changes to native runtime wiring, physical authority or authentication
admission in this checkpoint.

### Shelly transaction timing — scoped software correction

Receipt la-bloomml-shelly-cadence-characterization-20261204-v1 passed
at 3b50d90. The 5 s budget can expire after Set at a 1 s poll cadence.
Use a transport-specific provisional 12 s overall budget for the four
separate dispatch/receive pairs (8 polls, nominal 1 s plus jitter); other
async transports retain the default 5 s. Preserve the current safety and
lifecycle check on every owner poll, no automatic retries and no change
to the climate cadence. A simulated 1.1 s poll interval regression covers
one successful transaction, while the old explicit 5 s deadline remains
a failing transaction characterization. This is not a measured native
latency guarantee. Before enabling the native write port, implement a
separate short queue-dispatch authorization lease (distinct from reply
and overall deadlines), check it at worker dispatch, and qualify delayed
worker/cancellation/drain behavior. The longer total budget alone does not
admit live maintenance; no hardware action or listener wiring.

### Write dispatch freshness — software only

The 12 s overall transaction budget passed nine selected host suites,
formatting and architecture at 972d61f (receipt
la-bloomml-shelly-transaction-budget-check-20261204-v1).
A separate provisional 250 ms queue lease now bounds Set dispatch at the
existing worker exchange boundary, without shortening the reply deadline.
Expired queued writes must produce no exchange; tokens remain consumed,
with no retry. Read diagnostics retain their existing deadline. This is
not a guarantee about an already dispatched HTTP operation or the physical
relay. Native scheduling/latency and maintenance admission remain open;
no live worker wiring or hardware action. New lease tests are pending.

The dispatch-lease regression and locked ESP32 compilation passed at
 a3dd1c6 (la-bloomml-shelly-write-dispatch-lease-check-20261204-v1):
9 selected host suites, five architecture gates, 70% app partition free.
Native timing remains unqualified. The maintenance completion/report now
carries device-reported relay evidence separately from independent physical
observation; a mismatched report fails closed. This enables future socket
API correlation without inventing relay or load state. Tests pending.
No runtime wiring or hardware action.

The correlated readback change passed nine host suites and five architecture
gates at a9f2711 (la-bloomml-maintenance-readback-check-20261204-v1).
Add exact taken-request authorization query to SocketApi and exact raw
sequence cancellation to the existing maintenance owner. Cancellation is
conservatively fault-locking, including before reservation; no retry or
new write is admitted. Future serialized integration must recheck before
each owner poll and drain any outstanding network work before reuse.
This is a portable seam only, not a native route or physical activation.
Inventory/role capacity remains a separate unresolved integration gate.

Exact revocation passed ten host suites and five architecture gates at
65c884f (la-bloomml-exact-revocation-check-20261204-v1). Add isolated
commissioning raw admission to the same maintenance owner, independent of
role capacity. Only an unassigned endpoint with explicit async actuator
binding, in MaintenanceOnly/MaintenanceLocked, can enter this path. No
synchronous fallback, no role state mutation, no automatic rearm. Keep
single-flight request/result, existing safety checks and fault locking.
This only covers async commissioning (Shelly); RF unassigned binding and
serialized SocketApi integration remain open. No native route/wiring or
hardware admission. Regression pending.

Unassigned async commissioning passed ten host suites and five architecture
gates at 48f9619 (la-bloomml-unassigned-commissioning-check-20261204-v2).
Extend the same isolated owner to explicit synchronous RF bindings. Pin the
transport at admission and reject conflicts or changes; no async-to-RF
fallback, no new RF identities, no role-state mutation, no claimed relay
readback from RF. A failed commissioning transmission fault-locks. Native
RF admission checks the existing registry and diagnostic readiness only;
currently the registry has three known entries, not a discovery mechanism.
Tests and native build pending. No hardware commands or flashing.

RF and Shelly commissioning passed 12 host suites, five architecture gates
and locked ESP32 compilation at 8a95c4f (70% app partition free; receipt
la-bloomml-rf-commissioning-check-20261204-v2). Add a portable serialized
SocketMaintenanceBridge, pin the API transport through owner admission,
including already role-bound endpoints, and correlate the exact raw
sequence with completion. Shelly requires matching relay readback; RF
reports sent only. Owner readiness/cancellation is checked before each
poll; no extra tick/task or hardware wiring. Integration regression pending.
Native HTTP owner marshaling, credential bootstrap and physical target
inventory remain open. No real outputs admitted.

The portable socket maintenance bridge passed 12 host suites, formatting
and five architecture gates at 3dc3251 (la-bloomml-socket-maintenance-bridge-check-20261204-v1).
Project readiness using explicit current service admission and per-endpoint
evidence plus the existing owner's transport binding. Clear every socket's
readiness when leaving maintenance, including fault-lock; revocation stays
latched for the exact taken request. Native caller must refresh before each
owner poll; no live evidence producer or listener is wired yet. Regression
pending. No physical commands.

Readiness projection qualified at 3e9287a (12 host suites, format and
architecture; la-bloomml-socket-readiness-projection-check-20261204-v2).
Introduce a portable single-flight HTTP-to-owner mailbox with a fixed
512 B request and 16 KiB response, no second mutable socket inventory.
Epoch and deadline are checked before owner mutation and response collection;
queued cancellation does not execute the command. Once owner handling starts,
a lost response cannot undo a reservation. The native integration must revoke
socket readiness on session/service loss before bridge polling, drain a
running mailbox, and never retry a write automatically. No listener or
runtime instance yet. Mailbox host regression pending.

The bounded HTTP mailbox passed its selected host suite, formatting and
five architecture gates at 144eb25 (la-bloomml-socket-http-mailbox-check-20261204-v2).
Expose the live authentication session epoch on the serialized auth owner.
Each successful login rotates it, including replacement on the same service
admission; expiry and revocation expose zero. The bridge revokes old pending
requests on epoch changes even without an observed disconnected cycle.
Native wiring must convey epoch from auth owner without sharing its token
or calling its methods concurrently; current work remains portable only.
New session/maintenance regression pending; no listener or physical changes.

Session rotation passed both targeted host suites, format and five
architecture gates at 7c726fa (la-bloomml-session-epoch-check-20261204-v2).
Publish only the session epoch, service generation and existing policy's
absolute expiry through a task-context mailbox; no token crosses owners.
Compose HTTP servicing and bridge polling around the existing maintenance
tick, rechecking live admission after HTTP handling and after the tick.
Native callers still need the unique live HTTPS service generation and
fresh monotonic clock, plus endpoint readiness. No listener or physical
outputs wired. New host regression pending.

Session grant and owner cycle qualified at 40194a2: two targeted host
suites, format and five architecture gates (receipt
la-bloomml-session-grant-owner-cycle-check-20261204-v2). Reuse the server
lifecycle's existing admission counter for HTTPS session observations. Its
published station/service pair is coherent and rechecked around live station
readiness. Same-station restart invalidates old service epochs. This gate
is not TLS authentication. No listener or physical changes; targeted host
and locked compile qualification pending.

Unique server admission qualified at f30194b: 3 host suites, format,
five architecture gates and locked ESP32 compilation (70% free; receipt
la-bloomml-native-server-admission-check-20261204-v2). Add compile-only
EspHttpsServer transport using secure mode only, bounded SDK resources,
existing start/stop owner and exact route classifier. Wildcard SDK dispatch
is not route authorization: unsupported raw targets are rejected. The
serialized request handler still needs concrete authentication, same-origin
body handling, asset/status serving and socket mailbox integration before
any live instance. No credential provisioning, server activation or flash.
Native compile and SDK symbol qualification pending; unreferenced code may
be discarded by linker. No active TLS memory/latency claim.

ESP-IDF HTTPS transport compiled at 74a21c6, object verified, format and
five architecture gates passed (la-bloomml-native-https-transport-check-20261204-v2).
Add the concrete serialized HTTP handler: immutable public app shell over
HTTPS, one HttpOnly/Secure/SameSite=Strict host cookie, exact same-origin
POST, existing session owner and grant, authenticated status/sockets.
Socket requests use the existing bounded mailbox, no physical calls or
automatic write retry. A lost response after reservation is indeterminate;
next request drains abandoned responses and must explicitly refresh.
Provisional HTTP owner handoff budget 3 s, status freshness 5 s; native
latency/stack/heap and linked resource measurements remain unqualified.
Asset table generation, UI login, runtime composition, volatile enrollment
and operator-present trust bootstrap remain open. No listener or flash.

Native handler qualification at 290a7d2: three host suites, format,
architecture and locked ESP32 compile passed (70% free; receipt
la-bloomml-native-admin-handler-check-20261204-v2). Add minimal browser
login/logout using the HttpOnly cookie; no browser-side token persistence,
HTTPS-only credentials, explicit single requests and session-expired handling
for sockets. HTTP preview remains offline. Status projection remains offline
until wire decoding is qualified. Browser tests/build/packaging pending.
No runtime instance, flash or physical authority.

Browser login/logout qualification f81246c: seven targeted web tests,
typecheck, lint, five architecture gates and native package 201862 bytes
(la-bloomml-native-web-session-check-20261204-v1). Generate immutable C++
asset table from the same bounded package, checking payload hashes before
emitting; retain it explicitly in the compile-only ELF to measure linked
flash size. No new filesystem, runtime instance or deployment. Generator
and linked asset qualification pending; TLS runtime cost still unknown.

Immutable embedded assets qualified at 29ea951 (8 Python tests, format,
architecture and locked ESP32 link; all eight payloads found byte-for-byte
in the application image, 201862 bytes, 65% nominal partition free;
receipt la-bloomml-native-embedded-assets-check-20261204-v1).
Add firmware-lifetime EspNativeAdmin composition for existing server,
authentication, session publication, HTTP mailbox and socket bridge. It
owns no physical transport and performs no tick or task creation. Live
endpoint evidence is supplied by the existing maintenance owner; missing
evidence rejects switches. Explicit caller supplies credentials, assets,
and live service enable predicate. No instantiation or activation yet;
compile check pending. Linked TLS/handler footprint and live RAM, stack,
latency remain unqualified. Existing runtime tick wiring, verified target
inventory and volatile operator bootstrap remain required.

EspNativeAdmin composition compiled at 620504d (format, architecture,
locked ESP32 compile and object verified; receipt
la-bloomml-native-admin-composition-check-20261204-v1). Connect optional
native admin services immediately around the existing maintenance tick;
default null pointers keep existing behavior, including normal profiles.
The existing coordinator remains the sole tick owner. Retain a non-invoked
link probe in the HTTPS compile profile to expose SDK link errors rather
than claim that unreferenced objects measure actual flash use. No native
instance, task or credentials are installed. Linked qualification pending.

Runtime hooks and linked native HTTPS passed at 20510fd: app size
0x1904b0 (61% free), link map includes TLS start/stop, native admin probe
and embedded assets, clean receipt la-bloomml-native-admin-runtime-link-check-20261204-v2.
This is not native execution or RAM/latency evidence. Add a single explicit
Shelly commissioning configuration (endpoint and channel/location), derive
both worker and adapter bindings from it, and accept the optional async
transport in RuntimeOutputOwner's existing maintenance control. Defaults
remain unchanged. No target identities invented, no task or listener
started, no flash. Test/compile qualification pending. Explicit live
evidence and isolated maintenance boot admission are still required.

Shared Shelly commissioning configuration passed at 6234ea6: two host
suites, format, architecture, locked ESP32 compile, clean receipt
la-bloomml-shared-shelly-commissioning-check-20261204-v2. This image did
not include the generated assets; do not compare its 66% free directly
with the full linked image at 20510fd. The shared worker requires one
monotonic RPC token namespace, while diagnostic and command transactions
have independent logical counters. Add bounded token translation at the
existing maintenance port, preserve logical response correlation, consume
cancelled IDs and reject stale/mismatched replies. No second worker or
live diagnostic integration yet. Focused test and compile pending.

Shared RPC token translation passed at ac54f75: targeted Shelly host suite,
format, architecture and locked compile (receipt
la-bloomml-shared-rpc-sequencer-check-20261204-v2). Add explicit read-only
identity/status probe using the same serialized maintenance RPC port,
with per-channel evidence, live station generation and conservative
30-second evidence lifetime. Only the existing owner may start it when
maintenance is idle; no periodic retry, automatic switching, new task or
live integration. Probe results are reported relay state, not independent
physical feedback. Provisional expiry and native scheduling need testing.

Shared commissioning read-only probe qualified at 39ae7e8: targeted
Shelly host suite, format, five architecture gates and locked build,
clean receipt la-bloomml-shared-commissioning-probe-check-20261204-v2.
The probe now permanently clears evidence on observed station loss,
generation change, clock regression and expiry, including while idle.
A fresh explicit read-only probe is required to restore evidence; an old
sample cannot be resurrected on recovery. Targeted regression pending.

Idle evidence revocation passed at 208b908 (selected Shelly host suite,
format and architecture; receipt la-bloomml-commissioning-evidence-revocation-check-20261204-v2).
Use a portable commissioning transport around the existing adapter/probe:
fresh channel identity/status gates reservation and every poll. Verified
relay completion updates the cached relay without extending identity
freshness; power is cleared, failure/cancel invalidates the cache. The
native owner delegates to this transport. Test and locked compile pending.
Native readiness projection, explicit probe scheduling and credential
bootstrap remain open. No listener, hardware activity or flash.

Evidence-gated transport qualified at 18373fd (Shelly host suite, format,
architecture, locked build; receipt la-bloomml-evidence-gated-transport-check-20261204-v2).
Native readiness and relay projection passed at c0cff8a (2 host suites,
locked build; la-bloomml-native-shelly-projection-check-20261204-v2).
Explicit refresh starts a bounded read-only sweep only when evidence is
missing and maintenance is idle. Qualified at fa2c0ce (3 host suites,
format, architecture and locked build; receipt
la-bloomml-native-refresh-sweep-check-20261204-v1). This is still not a live
browser/device result. Add explicit BLOOMML_LAB_NATIVE_COMMISSIONING=1
for a separate compile-only MaintenanceOnly boot. Normal and HTTPS compile
profiles retain previous startup mode; RF and normal physical outputs are
forbidden in this profile. No listener, worker instance, secrets or flash.
Profile qualification pending. Next: compose a single boot owner with
explicit inventory, volatile credential input and trust evidence.

Isolated commissioning profile qualified at 8d5d9de: clean ESP32
compile, dedicated build, unsafe RF configuration rejected, architecture
and format gates passed (receipt
la-bloomml-isolated-commissioning-profile-check-20261204-v1). Add boot-time
Shelly inventory population directly from the shared transport owner's
immutable configuration. IDs use the explicit endpoint mapping, exclude
meter-only channels, and default to unnamed/not ready. Bind the native
admin to that same owner before any server start; the coordinator no longer
passes an independent Shelly pointer. No live instance or real target
configuration yet. Host/compile qualification pending.

Shared native inventory binding qualified at 7c43396 (3 host suites,
format, architecture and isolated compile, clean receipt
la-bloomml-shared-native-inventory-check-20261204-v2). Add volatile
one-time password record enrollment using the existing PBKDF2 primitive,
explicit qualified salt entropy, no default password or replacement of
an existing record. The local commissioning owner must clear the input;
no live credential ingestion, persistence, listener or flash. Native
crypto regression and isolated compile pending.

Volatile password enrollment qualified at 64d5f62: format/architecture
passed v2; host mbedcrypto vector and isolated ESP32 build passed v3
(receipt la-bloomml-volatile-password-enrollment-check-20261204-v3).
Add explicit dedicated server lifecycle task (8 KiB provisional stack,
250 ms poll), only launchable after binding a Shelly owner and providing
immutable live trust reader. The same reader rejects HTTP/session/owner
admission immediately on trust loss rather than waiting for task polling.
Trust loss must remain latched until observed; no automatic recovery or
trust producer yet. No runtime instance, real credentials or flash.
Focused host and isolated compile qualification pending.

Dedicated server lifecycle task qualified at 0ae2ac4 (3 host suites,
format, architecture, isolated ESP32 build; receipt
la-bloomml-native-server-task-check-20261204-v2). Connect its live gate to
the existing RTC evidence consumer with single-confirmation, latched
revocation shared by task-context readers. Initial clock policy is
provisional: 3 s sample freshness, 30 min confirmation, 2 s skew. The
operator reference must match the current exact snapshot; no network
confirmation, system wall-clock synchronization or actual credential
bootstrap is implemented. No listener or flash. Targeted tests pending.

Native RTC admission qualified at 002df8d: 3 host suites, format,
architecture and isolated ESP32 compile (receipt
la-bloomml-native-clock-admission-check-20261204-v2). Wire the actual
isolated runtime entry to a nullable explicit NativeCommissioningMaterial
from a future local operator ingress. The default app_main passes null;
no Shelly or HTTPS owner begins. If supplied, use one static optional
Shelly owner, inject its transport into the existing OutputMaintenanceControl,
and bind the same owner to the native admin and coordinator. Reject overlap
with climate-role endpoints. No automatic maintenance entry or RF, no
stored/default credentials, no live provisioning provider. Explicit local
clock reference callback is nonblocking and tied to the exact cycle sample.
Identity validation, SDK clock synchronization, actual local ingress and
RAM/native latency qualification are still required before activation.
Isolated runtime link/build and memory audit pending.

Isolated boot composition qualified at 145f559 (format, five architecture
gates, compile/link; receipt la-bloomml-native-boot-composition-check-20261204-v2).
Without assets, image 0x16bb20, 64% app partition free; linker DIRAM
237647/341760 bytes, 104113 bytes remaining. This is not free runtime heap.
Correct native clock admission: initialize SDK wall time only after exact
local UTC confirmation; successful settimeofday is required before TLS
admission. Current invalid RTC sample revokes before maintenance; reader
monotonic capture is inside the trust guard. No RTC hardware write, live
provider, listener, or flash. Compile/test and full embedded-image size
qualification pending; actual TLS/KDF/heap/stack timing remains untested.

Full native commissioning image qualified at 568d2d9 (receipt
la-bloomml-native-full-image-clock-check-20261204-v2): 3/3 focused host
suites, five architecture gates, format, clean tree, ESP32-S3 build and
size, all 8 assets verified byte-for-byte in the final image (201862
bytes). Image 0x19d370, 60% nominal app partition remaining; 104105
bytes linker DIRAM remaining. No actual runtime heap/stack measurements.
The dedicated profile requires certificate time validity and disables
crash capture. The actual entrypoint still passes null commissioning
material: the build contains the runtime wiring but does not start
an admin server or shared Shelly worker on hardware.

Next vertical slice is the operator-owned private local provisioning
path, not another parallel server or transport. Proposed lab sequence:
1. Prepare a bounded volatile local material ingress over physical USB
   before runtime entry, with exact TLS identity/origin validation and
   explicit endpoint allowlist. Keep normal boot unaffected, no secret
   echo/logs/dumps, no persistent credentials or default password.
2. Use a unique browser-trusted device identity and local password;
   credentials/trust installation remain strictly on the operator's
   machine and device, never in the repository or task receipts.
3. Review private ingress with synthetic material, then obtain explicit
   approval for flash and an attended, outputs-locked native session.
   Read-only Shelly identity and status first; no Set, RF TX, or
   automatic maintenance entry. Measure heap/stack and TLS/KDF timing.
4. Only after separate confirmation of an unloaded socket and operator
   permission, enter maintenance using the existing owner and qualify
   one explicit switching command and readback. No ML/IPO activation.
No new physical authority granted. Installed 594a703 unchanged.

Private USB material v1 structural decoder added. It accepts a bounded
explicit binary frame (private IPv4 origin, exact Shelly inventory,
PBKDF2 verifier, DER certificate/key views); no raw password, clock
authority, or switching permission in that frame. Synthetic regression
covers truncation, bounds, invalid targets, zero verifier and trailing
data. Caller owns and wipes the frame. TLS identity/SAN and key validation,
one-shot USB receive, and operator UTC confirmation remain separate.
No actual ingress, credentials, listener or flash. Host test pending.

Structural decoder qualified at 8825235 (host, format, five architecture
gates, clean receipt la-bloomml-native-private-material-check-20261204-v2).
Add one-shot fixed-buffer ingress with exact two-byte big-endian frame
length, 30 s provisional timeout, rejection on regression, malformed or
excess batch input. On failure erase the verifier and entire frame; no
rearm/fallback. Accepted views remain owned by the receiver until discard.
UART caller must suppress echo, erase scratch, and drop later bytes.
This is portable ingress only, no live port, trust or credentials. Test pending.

One-shot private receiver qualified at 47fd633 (host, format, five
architecture gates; la-bloomml-native-private-ingress-check-20261204-v2).
Correct initial read-only commissioning: fresh Shelly relay evidence may
be presented with switch_ready=false. Explicit authenticated GET may
start a read-only probe in idle isolated BootLocked without entering
maintenance. The existing switch gate is unchanged; no implicit writes,
new provider, live USB, or flash. Targeted host/ESP compile pending.

Read-only BootLocked probe separation qualified at e0883c6 (format,
architecture, 2 targeted host suites, isolated compile; receipt
la-bloomml-native-readonly-boot-check-20261204-v2). Add canonical private
IPv4 HTTPS origin parsing and pre-listener SDK validation of DER leaf
certificate validity interval, exact IP SAN, and matching private key.
Only the dedicated server task invokes crypto after Wi-Fi/time admission.
Browser trust installation and matching actual station IP remain separate
requirements. No TLS identity supplied, live USB, or hardware changes.
Host origin regression and SDK compile pending; certificate behavior
requires synthetic SDK/native evidence before activation.

Canonical private origin and SDK identity compilation qualified at
7189455 (host, format, five architecture gates, isolated compile; receipt
la-bloomml-native-identity-check-20261204-v2). Certificate behavior still
requires synthetic runtime verification. Extend the existing station event
snapshot with coherent IPv4; IP changes advance the existing generation.
Native HTTPS checks exact configured IP at lifecycle/HTTP admission and
before starting TLS. No DHCP change, static addressing, hardware action
or new credentials. Host generation regression and SDK compile pending.

Station IPv4 admission qualified at b56aa91 (3 host suites, format,
architecture, isolated compile; receipt
la-bloomml-native-station-address-check-20261204-v2). Implement isolated
asset-equipped boot provider: one UART owner receives UTC8 (big-endian
Unix seconds supplied immediately before frame by local operator), length2
and BLM1, with existing 30 s limit and firmware-lifetime storage. Reject
into reset-only hold, no fallback to command console. Accepted origin and
credentials remain volatile. The reference is projected onto the first RTC
sample within 120 s; existing clock consumer independently checks skew.
Wi-Fi still uses existing private console after accepted boot. Endpoint
write callback is unconditionally false for this initial read-only build.
Only the explicit isolated profile with linked assets enters this provider;
ordinary firmware and compile profile without assets stay unchanged.
No physical port access, firmware upload, live identities, or trust changes.
Host reference regression and full linked compile pending. Host-side private
sender and synthetic TLS behavior qualification remain necessary.

Full asset-equipped boot provider qualified at 98efb76 (host, format,
architecture, linked boot owner, 8/8 assets, 60% app partition remaining;
97377 bytes linker DIRAM remaining; receipt
la-bloomml-native-boot-bootstrap-check-20261204-v2). Add local operator
CLI tools/native_bootstrap.py, with validated inventory, DER IP SAN/key/date
checks, hidden password and PBKDF2 verifier, explicit port and boot marker,
no file export or logging of payload. Synthetic test uses mock serial only.
Python runtime may retain immutable intermediate secret copies until exit;
run only as a short local process, not in agent/task logs. Local trust and
actual UART/TLS qualification still pending. No firmware upload.

Read-only commissioning software checkpoint (073a575):
- Local sender: 8/8 synthetic Python tests, Ruff, clean tree.
  Receipt la-bloomml-native-bootstrap-sender-check-20261204-v1.
- Production validator function executed with host mbedTLS: 6/6 PASS.
  Correct SAN/key accepted; wrong SAN/key, expired certificate, truncated
  DER and invalid origin rejected. Host random adapter only, no live
  listener or device. Receipt
  la-bloomml-native-sdk-identity-runtime-check-20261204-v1.
- Full linked image at 98efb76 qualified before sender-only change.
  8/8 assets, 60% app partition remaining, linker DIRAM 97377 B.
Decision: stop autonomous software expansion. Await operator-present
read-only hardware acceptance and explicit flash approval. Confirm target
and USB port, physical loads secured, actual station/Shelly inventory,
operator-local trusted identity and credential entry before proceeding.
Read-only acceptance must verify boot ingress, Wi-Fi, native TLS/login,
relay readbacks, rejected Set, runtime memory/stack and control timing.
No maintenance entry, switching, RF TX, or ML/IPO activation. The existing
installed firmware 594a703 has not been changed. Hardware acceptance,
runtime resource margin and actual browser TLS remain unqualified.

## Active local HTTP network MVP — 2026-12-05

The HTTPS commissioning plan above is historical. The operator approved
ordinary HTTP, AP/STA/AP+STA and browser provisioning. Use NEXT_CHAT.md
for the active hardware procedure. No fixed station IP, certificate,
Shelly inventory or local terminal provisioning is required. The locked
profile exposes status and draft IPO, plus setup-AP-only network mutation.
The display supplies the per-device setup AP credentials; do not log
those credentials. NVS persistence is intentionally local and currently
not encrypted at rest. STA mode shuts down the AP on confirmed connection;
use AP+STA when ongoing access to network settings is required. A recovery
AP returns on connection loss. Manual physical setup-AP activation while
STA remains healthy is not yet implemented.

Software qualification: 135 web tests, 24 native C++ suites, 24 Python
tests, NVS fault regression, four headless browser checks on synthetic
network data and five architecture gates. ESP32-S3 build passed with 63%
app partition remaining. Receipts la-bloomml-wifi-mvp-integration-20261205-v1
and v2. Actual radio association, display readability, request interface
admission, reconnection and heap/tick behavior remain physical gates.

### Isolated lab transport — 2026-12-12

The operator moved the registered CrowPanel (MAC `a0:85:e3:f9:fc:14`) to
`/dev/cu.usbserial-110`. The guarded app-only installer uses this exact port
at 115200 baud; the former -130 port is no longer admitted. The serial monitor
must be closed. The actual running baseline `e6b982e7cc015474ebfa2a98513a94fb593fcd63`
was verified against the retained app SHA-256
`f15189912c1b0f7ae817b203cb9974dd21d6a4136dfa5a8b834dae0bf6c7048f`
and unchanged partition table, with all eight HTTP assets matching. This is
rollback evidence, not physical output admission. No NVS access or output
commands are authorized. Do not retry on a failed exact verification.
