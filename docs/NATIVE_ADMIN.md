# Native controller administration

Status: operator-approved direction; first slice removes the temporary Web
Serial operator surface and serial Shelly probe routing. The currently installed
firmware is unchanged. No HTTP service is enabled by this cleanup.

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
