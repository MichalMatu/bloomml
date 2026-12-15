# Native controller administration

Current target, 2026-12-14 — CORE SIMPLIFICATION + RUNTIME UNLOCK. [Product direction](PRODUCT_DIRECTION.md), [configuration flow](CONFIGURATION_FLOW.md), [current implementation status](CURRENT_STATUS.md).

## Local panel

The ESP32 serves the shared native React/shadcn panel over HTTP. AP/STA/AP+STA; Wi-Fi network access is the intended trust boundary. No Internet exposure. Other clients on the LAN have full panel access. No app login, owner proof, signed owner request, session, USB or desktop bridge prerequisite in normal operation. Existing historical HTTPS/signed-owner experiments are not current architecture requirements.

In the target flow Input and Output manage actual ESP configuration; Targets edit actual goals; Settings handles existing backup/import/export/reset; Network handles mode, SSID/password and time. Processing is observation only (ML/Rule decisions, fallback, confidence and learning progress), not a process/link editor. Full MVP goals follow [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md): temperature, humidity, CO2 regulation and optional user-scheduled lamp operation with ML climate coupling and independent thermal shutdown. Datalogger provides live view, full retained SD history and export per [product direction](PRODUCT_DIRECTION.md). Keep one shared design system and existing navigation. No separate persistent browser profile or duplicate device registry. A form may hold temporary edits until Save; configuration is committed by the existing firmware transaction. Reload, another client and restart reflect saved configuration.

Both Shelly and RF433 must support normal per-device OFF/AUTO/ON through the existing OutputSupervisor. Keep validation, actual identity, genuine independent Safety, fault and uncertainty handling, dwell and truthful evidence. A failed operation must not look successful. RF TX is not a physical readback. Avoid unrelated global readiness vetoes. Do not create a new command engine or alternate open-mode implementation.

## Runtime/API boundaries

Reuse the existing ESP HTTP listener, bounded request/response parsing, existing typed configuration and output ownership, serialized mailboxes where needed for real concurrency, and NVS journal/recovery. Request shape, size, revision/generation and bounded execution checks are not user authentication. Keep the one-second control loop free of blocking HTTP, storage or UI operations. No arbitrary RPC proxy or raw relay bypass.

Current read interfaces include `GET /api/v1/configuration`, `GET /api/v1/release`, `GET /api/v1/status`, `GET /api/v1/network`, `GET /api/v1/shelly` and `GET /api/v1/history/recent`. Configuration reads return the verified neutral NVS record and its stored generation. Writes use `POST /api/v1/configuration` and `POST /api/v1/output/control`. The HTTP task assigns request lifetime and listener identity. The runtime validates preview, boot, configuration, endpoint, lifecycle and revision before applying changes. Browser writes must come from the panel's origin. See [current status](CURRENT_STATUS.md) for deployment evidence.

Baseline SD worker supplies bounded recent NDJSON history; full retained archive access/export is not yet implemented. Extend existing logger/read interface with bounded pages or streaming, no arbitrary path, duplicate logger or database. Expose relevant measurements, targets, ML rationale, Rule comparison/fallback, Safety, commands, actual observations and learning/performance. Missing data is unknown, not zero; estimated/requested/observed states distinct. Retention and storage limits must be explicit; history access must not block control.

## Network and release

Retain existing AP/STA/AP+STA behavior, Wi-Fi password handling, provisioning/recovery and time settings. No secrets in diagnostics. Setup/network interface constraints that are genuinely needed to keep the device reachable should be distinguished from application authorization. Do not claim HTTP protects against other LAN clients or active MITM.

A factory-fresh recovery AP starts open. Its password is configured independently of the router password. Any client that can reach the local HTTP panel can configure the device and submit normal control commands through the supervisor.

Use the same native source for local developer preview and the device-served panel; `/api/v1/release` reports firmware Git SHA, frontend fingerprint and package manifest. Verify exact assets and source as part of a coherent release; a matching hash is not physical qualification. No repeated build/flash merely for documentation. Keep accepted rollback and registered target checks.

## Acceptance

Actual browser Add/Edit/Delete/Save, both socket transports OFF/AUTO/ON, truthful readback, cross-client/restart persistence, configured Input/Targets, observer-only Processing and full retained SD access/export. Test designated unloaded hardware only within applicable scope; finish OFF. ML authority requires applicable qualification; no new authority from this document. Use existing focused tests and mandatory exact-source gate within integrated acceptance. [TEST_LAB.md](TEST_LAB.md) covers verification; [NEXT_CHAT.md](NEXT_CHAT.md) covers continuation.

Historical read-only, HTTPS, signed-owner and locked milestones are preserved in [Git history](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/NATIVE_ADMIN.md), not active product instructions.
