# BloomML — product direction and architecture boundary

Decision date: 2026-11-07. This document describes the intended product and current limitations; it does not authorize ML to actuate hardware.

## Native operator administration (2026-12-05)

The first usable panel is an ordinary local HTTP observer with DHCP, using
existing UI and firmware status data. No certificate, fixed IP or login is
required for this read-only trusted-LAN profile. No Internet exposure or
physical writes; future write authority remains a separate decision.

The operator approved an ESP32-hosted admin application and same-origin
versioned API in place of the temporary Web Serial Sockets panel.
[NATIVE_ADMIN.md](NATIVE_ADMIN.md) owns the migration order. Reuse the IPO
draft and existing runtime owners; no parallel product, arbitrary RPC proxy,
or physical authority is introduced. Previous browser USB commissioning
instructions are superseded.

## Extended local network MVP (2026-12-05)

Operator approved AP, STA and AP+STA, Wi-Fi scanning and manual SSID entry,
persistent configuration, automatic reconnect and AP recovery, with one
responsive native panel (Dashboard, IPO, Network, System). Use the existing
shadcn/Radix Nova design system; AGENTS.md is the strict frontend contract.
Keep one native Wi-Fi owner and one HTTP listener. Do not build a parallel
web app, Wi-Fi manager or custom theme. Do not require a terminal for
normal provisioning. First boot and STA recovery use a WPA2-protected
device AP; unique AP access material must be obtainable at the physical
device, not hardcoded or exposed by the LAN API. Network writes are admitted
only on the protected AP interface, with exact Host and Origin checks,
bounded request bodies and no secret readback. The STA-facing panel remains
read-only for hardware; network configuration does not imply IPO activation.
Keep the AP reachable until a new STA connection is verified, persist only
validated configuration, distinguish configured and effective modes, and
recover on a failed association. No HTTPS, captive portal, cloud, MQTT or
physical outputs in this milestone. Flash only the qualified locked profile.
The staged driver implementation shares the station owner. Do not activate
the setup AP until the per-device credential acquisition path and persisted
profile lifecycle are qualified. The existing physical e-ink System view is
the intended local-only display of a unique generated setup AP secret.
Do not put that secret in logs, SD telemetry, HTTP responses or agent receipts.
The ordinary NVS store is not encrypted at rest; do not claim otherwise. No default shared AP password.


## IPO v2 evolution (2026-11-07)

The operator homepage now edits a bounded, draft-only **DeviceProfile v2**, with device/driver instances, prioritized signals, typable processing, output roles and many-to-one links. Fixed v1 is preserved at `/lab/profile-v1`; v5 research at `/lab/v5`. Actual hardware still uses fixed Mint and three RF433 outputs. The typed transaction exists in firmware source and diagnostics show stored vs active, but production `ClosedIpoActivationGate` prevents apply. The offline draft is not active ML or hardware configuration. Details and capability truth are in `CONFIGURATION_FLOW.md`.

## Product promise

An operator should be able to:

1. Describe the real growbox hardware: sensors, physical outputs, mappings, capabilities and availability.
2. Choose environmental targets, schedules and safety limits.
3. Start autonomous control without choosing a training algorithm, simulator, model file or firmware build profile.
4. See current readings, decisions, execution evidence, alarms and safe fallback state.

The machine does the rest **only within proven capabilities**. A transparent deterministic controller remains the safe production fallback; ML/MPC earns control authority through evidence, not through a UI toggle.

## One product, three deliberately separate surfaces

| Surface | Intended audience | Current implementation | Direction |
| --- | --- | --- | --- |
| Production setup + status | Growbox operator | **One offline IPO v2 setup draft** on browser `/`; firmware still fixed Mint and e-ink observer-only | Add safe profile apply/persistence/readback and live status through existing runtime owners |
| Local hardware/demo service | Developer/technician | `tools/panel/`, serial protocol with **research v4** scenario controls | Developer diagnostics only; never represent as the production configuration backend |
| Research v5 + 3D | Research/design | `web/` now keeps v5 on `/lab/v5`; `/chamber-3d` is optional independent geometry | Keep as clearly marked research/design surfaces, not a physical simulation or device backend |
| Physics / ML / MPC lab | Research/development | `tools/ml/`, simulator, replay, Kaggle and runtime-isolated MPC | Offline qualification, training, failure analysis; no runtime dependency |
| E-ink | Device operator | `src/climate/display/` | Status/diagnostics observer; not a control-authority owner |

**Never silently convert a v4/v5 research JSON export into the v6 production runtime.** The present schema families are different, with distinct feature/output counts and meanings:

- Research v4: `schemas/environment-controller.json`, 128 features / 15 outputs.
- Browser research v5: `web/schema/environment-controller.v5.json`, 228 features / 25 outputs.
- Production climate-v6: `schemas/environment-controller.v6.json`, 44 ML features / 6 climate outputs. This is an inference contract, **not yet a complete operator device-profile API**.

The v2 **draft** of the operator setup is a bounded, versioned **device/signal/process/output graph** (real sensor identity/role, output role/transport, targets, schedules, physical limits). It must be mapped through existing application/runtime/output owners, not implemented by sharing experimental schemas or exposing raw RF. The offline v2 draft UI, a strict firmware parser, read-only IPO NVS boot inspection, and a fixed-board signal selector exist in source; safe active apply and physical device qualification remain open; the real-input CrowPanel ESP-IDF build passed at source `1a1b3de8`. See [CONFIGURATION_FLOW.md](CONFIGURATION_FLOW.md) before any additional implementation.

## Runtime authority and safety

```text
validated operator profile + real measurements + schedules
                     |
          deterministic Rule fallback
                     |
     optional, measured ML/MPC proposal
                     |
      safety/availability/arbitration
                     |
     OutputSupervisor -> transport
                     |
       execution evidence + logging
```

- Rule control is currently authoritative. ML is shadow/research-only on `main`.
- `OutputSupervisor` is the single configured-output owner. An ML proposal must not bypass safety, thermal interlocks, real sensor validity, persistence or execution-truth checks.
- Missing/stale sensors, unknown output state, poor model confidence or timed-out inference must fail safely.
- ESP32-S3 remains autonomous/offline. Mac/Kaggle/GPU are training and development infrastructure only, never a production control dependency.
- The preserved 2026-11-04 MPC research has a limited success case but **19/22 hard scenario failures**. Safety retest on the latest research patch is not yet independently confirmed. Do not enable MPC on hardware from these results.

## Product sequencing

M01–M05 software milestones are closed in scope; M06 is the next software integration milestone (see [NEXT_CHAT.md](NEXT_CHAT.md)). IPO remains draft-only; alternative equipment configurations are not physically qualified. **H0 passed on 2026-11-27; H1 remains partial and deferred. Resume only after operator preparation and fresh isolation confirmation; supervisor-owned lock and authenticated apply API remain blocked.** See [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md) and [NEXT_CHAT.md](NEXT_CHAT.md). Real-data telemetry and ML shadow qualification follow a proven operator path, not vice versa.

## Immediate non-goals

The 110-commit research history is now merged into `main`, but the research remains runtime-isolated. No forced integration of v4/v5/v6; no deletion of panels or old evaluation evidence; no new model training solely to increase scores; no new cloud/runtime dependency; no new firmware output authority.

See `AUDIT_STATUS.md` for what has been tested in this audit, and `NEXT_CHAT.md` for the next bounded, closable sprint.

## Operator sockets module — implementation boundary
One application, an explicit USB-local socket service surface, no second automation
controller. The compiled Mint registry supplies three known role/endpoint bindings;
future discovery/renaming and persistent role changes belong to the existing IPO
draft/profile owner, not a second registry. The firmware socket commands are
socket status, socket set <role> on|off, socket identify <role>. Identification
executes eight bounded steps via OutputMaintenanceControl, using a monotonic
interval of at least two seconds between steps. No browser timer owns output
execution. It is an unloaded-receiver diagnostic, denied outside MaintenanceLocked
and on conflicting hard safety; any failure stops the sequence and physical state
remains unknown. Check the receiver independently; RF TX is not physical ACK.
The isolated Lab startup keeps automatic transport disabled and cannot rearm;
normal firmware lifecycle remains unchanged. This work does not admit H1/H2/H3,
change active profile authority or make a browser draft live. The browser module
must distinguish queued commands, TX evidence, and unknown physical state.

### Language and Shelly extension
Source, comments, documentation and operator-facing UI strings are English.
Existing non-English text is migration debt, not a precedent for new modules.
The operator chat language does not set the product language.

The Sockets page is the single operator surface for RF433 and future Shelly
Gen3/Gen4 channels. Distinguish an independent read-only power meter from a
controllable actuator. A meter must never be treated as an actuator or master
cutoff by discovery. Bind each switch channel by verified device identity and
component ID, not IP alone. Use explicit Switch.Set with the desired Boolean
state, followed by Switch.GetStatus readback. Device-reported relay state,
power measurement, transport success and independent physical evidence are
distinct. Do not expose a generic RPC proxy, browser direct actuator writes, or
a second output owner. Preserve the existing supervisor and safety boundary;
first qualify the transport with fake RPC responses, then supervised unloaded
hardware acceptance. No discovery or registration implicitly switches power.
Reference: https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/

The initial Shelly channel contract is host-only. It verifies Gen3/Gen4
device MAC plus component identity, explicit actuator admission, requested
state and readback. It neither performs network I/O nor claims physical
qualification. A real network integration needs a bounded asynchronous
transport design: the existing synchronous OutputTransport::send contract
must not block the one-second control loop or report a queued RPC as
completed. Keep the hardware enable gate closed until that contract and
the real channel inventory have been qualified.

The Shelly RPC transaction slice now models one nonblocking, correlated sequence:
Shelly.GetDeviceInfo, Switch.GetStatus, Switch.Set, Switch.GetStatus. A bounded
deadline and a distinct dispatched-write flag preserve uncertainty on lost
replies. Meter-only bindings, changed device/channel identities, concurrent
requests and stale replies cannot cause an additional write. This slice is
tested using typed fake responses; it is not a wire client, a network worker,
an active adapter, or an independent physical confirmation. A real network
client must verify component availability, identity and authentication and
must not bypass the existing safety owner.

The real local inventory verified two single-channel Gen3 plugs and a
four-channel Gen4 strip, all six reporting relay state and power. Addresses
and identities remain operator-local, not compiled into the product.
The offline JSON-RPC codec uses the existing cJSON implementation and
correlates a bounded numeric RPC ID, source MAC suffix, component ID and typed
response. This is not authenticated transport and is not connected to a
physical output path. HTTP worker, trusted binding, asynchronous completion
integration, and unloaded-device acceptance remain open.

Live read-only POST RPC qualification: all three devices and all six switch
channels returned matching numeric IDs, source MAC suffixes and typed result
objects. The previous string-ID probe failed on all three devices. The codec
now uses positive signed-32-bit IDs without wraparound; exhausted transaction
IDs fail closed. No relay write was performed. Live Switch.Set and the actual
firmware network worker remain unqualified.
