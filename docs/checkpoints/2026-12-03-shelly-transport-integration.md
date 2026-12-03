# Shelly transport integration gate

## Evidence and scope

The inventory and native host C++ codec read-only acceptance are complete:
two Gen3 plugs and one Gen4 strip, six switch channels, nine correlated
read-only JSON-RPC replies. Device identity and channel status passed.
The actual receipt is
la-bloomml-shelly-live-codec-readonly-20261203-v1.
The tested source was f7615e892c5ab96f4fed7ee5f49547093f6b5bac.
This is a host/LAN qualification, not an ESP32 or actuator qualification.
No switching, flashing, NVS mutation, or automatic output admission occurred.
Addresses and MACs remain operator-local.

## Existing execution boundary

OutputTransport::send is synchronous. OutputSupervisorExecutor records an
attempt and commits its binary policy immediately; OutputLifecycleExecutor
records the result, advances the step or retries; OutputMaintenanceControl
records a raw result and advances the identification sequence. A queued
network operation cannot return Completed, nor can NotAttempted be used as
a pending marker without changing these callers. Blocking network I/O in
send would stall the climate/safety tick. Do not overload these outcomes.

ConfiguredOutputEquipment already owns the driver/locator/endpoint mapping.
The built-in runtime composition currently supplies RF433 adapters only.
Extend that composition rather than registering an independent Shelly
automation owner, a browser RPC proxy, or a duplicate climate scheduler.

## Ordered implementation slices

1. Network and ownership preflight: enumerate the existing Wi-Fi/event-loop
   ownership, component dependencies, configuration and task budgets.
   Identify the single owner before introducing an ESP-IDF network worker.
   Station configuration must be explicit, private and separate from IPO
   graph documents. No hardcoded LAN credentials or production addresses.
2. Introduce a bounded asynchronous execution contract in the existing
   output layer, preserving synchronous RF433 completion behavior. First
   qualify a fake pending/completed/cancelled transport through the current
   maintenance path. Correlate completions to an immutable request identity
   and lifecycle generation; no double-send or early completion. Use a
   fresh safety/mode check before dispatch; stale queued ON must not survive
   fault/lock/cancel. The transport must expose uncertain in-flight effects
   separately from cancellation. Identification advances only after actual
   completion, and must stop on error.
3. Add an ESP-IDF HTTP worker with bounded queue, response size, deadline
   and cancellation/drain semantics, one owner of sockets, no redirects,
   no generic RPC interface, no implicit writes. First integrate only
   read-only GetDeviceInfo/GetStatus with the qualified codec. Measure
   climate-cycle latency, BLE sensor freshness, SD logging and memory
   before and during network failure. No runtime network write admission.
4. Compose explicitly provisioned Shelly actuator bindings and separate
   read-only meters. Bind verified device/channel and trusted network
   location. An advertised name, IP, source string or MAC alone is not
   cryptographic authentication. Handle credential/authentication policy
   explicitly; never treat discovery as write authorization.
5. Connect the existing maintenance owner to asynchronous switching for
   one supervised unloaded channel, only after prior slices pass. Use
   Switch.Set and a correlated fresh Switch.GetStatus; preserve physical
   uncertainty after lost replies. No blind retries. No automatic enable.
   Qualify mode changes, deadline, reconnect and cancellation including a
   late write, with a physical recovery procedure. Never switch the master
   supply/meter by default.
6. Extend the normal supervisor/lifecycle completion contract and qualify
   fault containment, cancellation, retry policy and dwell timing before
   any automatic use. Existing H1/H2/H3 gates stay closed. A Shelly OFF
   readback is not an independent thermal safety mechanism.

## Sockets UI

Maintain one Sockets page. RF433 identification remains separate from
Shelly device-reported relay readback and independent physical evidence.
The browser consumes a typed controller protocol, not arbitrary RPC.
Confirm real firmware console output matches the existing USB parser
before commissioning. No claim of browser/firmware E2E qualification
until real console framing and session tests pass.

The next code slice is the maintenance asynchronous completion boundary.
No full firmware build or flash is required for this design checkpoint.

The optional maintenance async port is host-tested only. It is not wired into
the board composition. It preserves the legacy synchronous RF path and
permits asynchronous reservations only in isolated maintenance startup.
Current safety and lifecycle generation are checked before every poll.
Completion commits only the exact pending request; a mismatched reply,
timeout, veto or failure fault-locks and cancels future dispatch. Physical
state remains unknown. Actual worker cancellation and in-flight write
containment are still unqualified; the interface is not a safety guarantee.

The Shelly maintenance adapter bridges the existing asynchronous owner to the
typed RPC transaction with a single-flight port. Each RPC phase dispatches only
on an owner-authorized poll; the next phase is never dispatched while consuming
the previous reply. The fake port qualifies cancellation, stale reply,
deadline, meter rejection and completion ordering. It is not a real HTTP
worker, and no board composition or physical authority has changed.

The ESP-IDF read-only HTTP exchange is a worker-side primitive, not a
runtime-integrated worker. It accepts only explicitly bound RFC1918 IPv4
locations and the two read methods, with no redirects or auth retries.
The body is bounded to 8192 bytes and parsed by the qualified codec.
The HTTP API's socket timeout is not a transaction deadline; worker
lifetime, task scheduling, Wi-Fi provisioning and hard drain semantics
remain separate gates. No firmware composition or output authority changes.

The read-only worker uses a single-flight mailbox and a dedicated
low-priority FreeRTOS task. The control tick submits or polls without network
I/O. Cancellation discards the eventual read result; the slot cannot be
reused until worker drain. Expired and stale results fail closed. No write
method is admitted. A slow HTTP exchange can still delay drain; the deadline
does not interrupt a blocking SDK call. Worker lifetime is firmware-long and
the first runtime composition must use static storage. No Wi-Fi credentials,
runtime instance, board link/build or hardware activation are included.

The Wi-Fi station owner is an explicit boot-time primitive, not instantiated
by the current runtime. It requires operator-supplied WPA2-or-stronger
credentials in RAM, disables Wi-Fi NVS usage and never embeds secrets in
the IPO profile. It does not silently adopt an existing default event loop.
Disconnect or lost IP clears readiness; no implicit reconnect is performed.
Partial initialization is not a restart path; a later integration must use
firmware-lifetime storage and qualify event sequencing and error cleanup.
The caller still owns credential provisioning and erasure. Board BLE/Wi-Fi
coexistence, actual connection and runtime admission remain unqualified.

Rollback preflight found two preserved binary candidates but neither matched
the previously recorded running app SHA-256. Flash remains blocked pending
an exact verified backup and operator-approved installation. The existing
service UART echoes input bytes and the Stage27C configuration captures
internal DRAM in flash coredumps. Do not send Wi-Fi secrets through that
console or via agent tasks. The private provisioning decoder is host-only;
it validates a bounded hex frame and wipes its output on rejection. Hex is
not encryption. Before integration, use an explicitly armed, dedicated
no-echo ingress, wipe every input buffer, keep credentials out of task
receipts and browser storage, disable secret-bearing crash capture in the
credential-enabled build and verify actual generated SDK configuration.
No credential intake or Wi-Fi activation is exposed by this slice.

The private ingress state machine is one-shot and retains exclusive input
ownership after malformed input or timeout until the next LF. It clears
accumulated secret bytes without allowing late fragments to fall through
to ordinary commands. Host tests use synthetic credentials only. It is
not connected to the existing echoing UART or a Wi-Fi initializer yet.
Integration must additionally wipe UART scratch buffers and ensure that
remaining bytes from the same private read batch cannot become ordinary
commands. No new runtime path is enabled by this slice.

The real-input component graph now has an explicit compile-only read-only
network opt-in. Its SDK overlay disables flash/UART coredumps; CMake rejects
an incompatible effective configuration. The stage27c wrapper refuses flash
and monitor operations with this opt-in. The actual component compilation
database, not a stand-alone miniature project, qualifies the four network
sources. This is not a linked firmware or runtime admission. The existing
default build retains its previous diagnostics. Actual private input routing
and static runtime composition must precede any credential-enabled install.

Real component compilation exposed that the full target configuration does
not guarantee lock-free std::atomic<State>. The mailbox now uses short
ESP-IDF portMUX critical sections for metadata only (std::mutex on host).
HTTP exchange and clock callbacks remain outside the guard. Actual
critical-section timing and BLE/Wi-Fi coexistence require board acceptance.

The opt-in read-only runtime now routes an explicitly armed one-shot Wi-Fi
frame through the private ingress. Ordinary UART echo is suppressed in the entire
opt-in build, even if the provisioning owner is unavailable; private batches are wiped and trailing
input discarded. Only the dedicated provisioning task initializes Wi-Fi;
the climate tick queues credentials and clears its copy. A static assertion
prohibits automatic physical outputs in this opt-in runtime. Compile-only
qualification is not hardware evidence: UART driver buffers, task lifetime,
SDK credential retention, startup timing, and BLE/SD coexistence still
need acceptance. Do not send real credentials before that gate.

The opt-in runtime now owns one explicitly selected diagnostic Shelly channel
per boot. The local USB command accepts a strict hex IPv4/MAC, generation and
component; it cannot scan, switch, retry, or persist the location. The worker
reads device identity before channel status. A disconnected, expired or
mismatched result is unavailable; a reported relay state is not physical
load confirmation. Fake-worker tests and real-component object compilation
are required. The selected worker allocates its task once on explicit request;
hardware timing, linked firmware, private input and exact rollback remain
unqualified. No credentials, real network requests or flash operations here.

Rollback recovery: the full and bounded app reads failed with serial transfer
corruption. Three verified 128 KiB chunks were recovered, but the fourth
failed; the exact original SHA was not recovered. The original firmware
returned to normal telemetry with transport disabled. No flash writes or
relay writes were attempted. Do not retry hardware reads automatically.
Continue independent software qualification.

The USB client now serializes entire logical operations, not just individual
requests, and invalidates a session on ambiguous replies or restart. New
scripted-stream tests use firmware-shaped records and fragmented replies;
they are not browser/board acceptance. Physical commands are never
automatically retransmitted.

Native installation at firmware 594a703 passed app-write verification;
the operator waived exact old-image rollback. The startup-aware passive
capture had 15 post-startup records, zero SCD41/BLE/SD errors, and increasing
sample and write counts. Offline Shelly requests were rejected, and native
private ingress rejected a synthetic invalid frame without echo. That
one-shot input is now consumed until reboot. No real credentials were sent.

The local web client adds the qualified private handshake, tied to the
exact native-tested firmware identity. The frame is sent only after the
explicit no-prompt arm marker, never through an ordinary console command.
Byte arrays are cleared; JavaScript strings and browser/USB internal
buffers cannot be guaranteed erased. There is no automatic retry,
persistence, logging, or physical write. Real network and browser acceptance
remain separate; only synthetic stream fixtures are used here.

## Sockets native parser and local preview — current status

Web source `89369f995e3c3c9c39463a4d10c15e793eca4bc8` passed 15/15 focused tests, TypeScript, lint and production build; the existing large 3D chunk warning remains. Receipt `la-bloomml-socket-console-native-parser-gate-20261203-v1` passed two parser contract tests with actual installed firmware responses. No credentials, flash, network requests or relay writes. The browser session itself and real network remain unqualified.

Preview receipt `la-bloomml-local-sockets-preview-20261203-v1` verified two local asset URLs against the preserved production build. Terminal status failed with `command_background_process_leak`, exit 126. Do not treat the detached server as operational or work around Local Agent cleanup. Operator-local foreground preview is the intended next step, using the preserved script under `$HOME/bloomml-sockets-local-preview-20261203-v1/serve.py`. No credential transmission through the agent. H1 remains partial, H2/H3 not admitted.
