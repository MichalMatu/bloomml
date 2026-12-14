# Architecture

**Target (2026-12-14):** [PRODUCT_DIRECTION.md](PRODUCT_DIRECTION.md) and [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Actual state: [CURRENT_STATUS.md](CURRENT_STATUS.md). Product order: [PROJECT_ROADMAP.md](PROJECT_ROADMAP.md). Display: [DISPLAY_UI_PORT.md](DISPLAY_UI_PORT.md).

## Configuration and product ingress

The local ESP HTTP panel is a view/editor of device-owned configuration, without an application admin authentication ceremony. Reuse the typed profile decoder, neutral inventory/capability compiler, single configuration transaction, durable NVS journal and actual runtime readback. Preserve true atomic transition, real independent Safety, identity, stale-generation handling and rollback; remove lab-only/global restrictions that do not serve those responsibilities. A genuine fault remains a fault. OutputSupervisor exclusively owns execution; both RF433 and Shelly use existing adapters. RF transmission is not independent physical readback.

Historical fixed Mint/ClosedIpoActivationGate and signed-owner stages are provenance, not the current target. Baseline still needs the CORE SIMPLIFICATION change; see current status. Rule authoritative, ML Shadow.

## Development-domain boundaries

[PROJECT_LAYOUT.md](PROJECT_LAYOUT.md) maps Product, Research Lab, Test Lab and Quality & Tooling to their existing directories. Product may consume only explicitly admitted, versioned artifacts through its existing typed contracts; it must not import or link experimental tools, notebooks or test fixtures. Research Lab may consume portable Product contracts and offline observations without granting runtime authority. Test Lab verifies both domains in isolated host/simulation or separately admitted hardware contexts; it does not own production decisions. Quality & Tooling enforces boundaries and evidence contracts without becoming a runtime dependency. No new runtime owners or automatic promotion.

## Stable design rules

The portable climate controller is independent from concrete sensor libraries and physical actuator transports. Hardware code produces semantic measurements and consumes semantic output intent through explicit application/runtime boundaries.

Normal configured physical output execution has one owner: `OutputSupervisor`.

Current deployed Rule remains authoritative; actual ML Shadow-only until qualified. Target: one joint ML-primary owner, automatic compromise/learning, Rule comparison/fallback and independent physical Safety. See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) for complete coupled scope; no separate temperature-only engine or manual optimization weights.

## IPO implementation ports (M02)

The application/control loop composes ClimateInputSource, ClimateProcess and
ClimateActuatorSink. The portable Rule controller implements ClimateProcess;
neither input nor output ports include the controller implementation.
ClimateInputContracts/ClimateSnapshotContract and ClimateRoleContract describe
normalized input/configuration and semantic roles independently of the adapters.
Measurements carry validity, age in ms and unit-named fields; unknown age means
unavailable in the diagnostic status contract. Rule retains its existing
validity/freshness predicate. The fixed-board selector may collapse
non-selected readings to
unavailable; its selection diagnostics remain separate.

The coordinator receives a ClimateClockSource and separately qualified
LampSafetyTemperatureSource. The CrowPanel composition binds the latter to
TP357 exactly as before; it cannot silently use a different climate source.
OutputSupervisor remains the sole configured-output executor. The existing
OutputTransport port is protocol-independent. One object may implement both
DeviceElectricalSource (device ID, W, Wh, validity/age) and OutputTransport,
without either port requiring the other. Electrical input is an extension seam
exercised by passing host tests. It is not wired to Rule and does not
constitute physical acknowledgement.
No new sensor/actuator driver, wire format or model is admitted here.

This M02 port description is historical reference. Current neutral profile composition and actual device support follow CONFIGURATION_FLOW and CURRENT_STATUS; fixed Mint is not a mandatory product inventory.

## Production real-input path

```text
native sensors / RTC / schedule sources
               |
               v
     ClimateApplication / climate-v6
               |
        ControlIntent + ScheduleIntent
               |
               +----------------------+
               |                      |
               v                      v
       Lamp SafetyEnvelope      maintenance lifecycle
               |                      |
               +----------+-----------+
                          v
                  OutputSupervisor
              resolver + binary policy
                          |
                          v
                 OutputPlan / command
                          |
                          v
               RuntimeOutputTransport
                          |
                          v
                 RF433 / Shelly adapters
```

One-way RF transport completion is command/transport evidence only; it is never physical acknowledgement.

## Runtime composition

The real-input runtime is split by responsibility:

- `ClimateV6RealInputRuntime.cpp` — bootstrap, conditional service composition and outer loop; oversized composition hotspot (do not add domain policy here);
- `runtime/core/RealInputRuntimeComposition.*` — construction, ownership and lifetime wiring;
- `runtime/core/RealInputRuntimeCoordinator.*` — one-cycle orchestration;
- `runtime/core/RuntimeCycleState.*` — bounded sequencing/cadence state;
- `runtime/core/RuntimeOutputTransport.*` — physical transport availability/truth boundary;
- `runtime/telemetry/*` — runtime/output telemetry;
- `runtime/console/*` — service-console routing/handlers;
- `runtime/diagnostics/*` — passive diagnostics;
- `output/*` — configured-output ownership/policy/execution;
- `rf433/*` — RF protocol and transport.

Invalid lifecycle/automation/maintenance reports fail closed by disabling physical transport readiness for the cycle rather than being silently discarded.

### NVS and durable-output ownership

Global ESP-IDF NVS lifecycle is owned by `RuntimeNvsOwner` in the runtime composition layer. It initializes NVS once before BLE and output persistence are started. Recovery erase for `ESP_ERR_NVS_NO_FREE_PAGES` / `ESP_ERR_NVS_NEW_VERSION_FOUND` is centralized there and is reported at boot because it resets durable state to safe defaults.

`BleClimateScanner` is an NVS consumer through NimBLE only. It must not initialize, erase or otherwise own the global NVS partition.

`RuntimePersistenceOwner` owns the durable output-policy/last-successful-command snapshot through `OutputNvsBackend`. When NVS is unavailable, the runtime keeps the configured shadow state store and safe output policy but leaves persistence disabled. A backend read error also keeps persistence disabled: safe defaults may be used for runtime policy, but an unreadable/unknown durable blob must not be treated as successfully loaded and later overwritten. A genuinely missing entry may initialize from safe defaults, while a decoded corrupt payload follows the explicit safe-default recovery path.

A failed persistence write does not mark the candidate snapshot as durable. The same snapshot remains eligible for retry. The real-input coordinator applies bounded exponential retry backoff (1 s, 2 s, 4 s ... capped at 60 s), rate-limits persistent-error logging and reports recovery after a later successful/unchanged synchronization.

## Output truth model

Requested, resolved, attempted/executed transport state and independently observed physical state are distinct concepts.

When physical transport is unavailable, `RuntimeOutputTransport` returns `NotAttempted`/`Unavailable`. It must not manufacture a completed execution state.

Raw RF remains an explicit maintenance capability behind the maintenance boundary; it is not a hidden normal-output path.

## Policy and safety ownership

- current Rule owns decisions; target is one qualified joint ML decision owner with Rule comparison/fallback;
- `BinaryActuatorPolicy` owns binary hysteresis/deadband/dwell behavior;
- output bindings own endpoint/policy mapping;
- lamp thermal safety owns the frozen `>=28 C` trip and `<=26 C` for 10 minutes recovery contract;
- transport layers do not own climate policy;
- maintenance diagnostics do not become normal automation.

## Display/UI architecture

The e-ink path is an observer, not a controller:

```text
runtime/output/sensor truth
          |
          v
     DisplaySnapshot
          |
          v
    DisplayPresenter
          |
          v
 lib/growbox_display_model
     DisplayPageModel
          |
          v
 lib/growbox_clay_ui (C++20)
  Clay layout + monochrome raster
          |
          | writes only during open frame transaction
          v
 backend-owned 296x128 framebuffer
          |
          v
 async DisplayAsyncTransaction/service
          |
          v
 native SSD1680 backend / SPI / GPIO
```

`lib/growbox_display_model/` is a neutral C++17 data boundary only. It owns bounded page/line DTOs and must not acquire navigation, warning derivation, refresh cadence, rendering, hardware access, sensor truth or output/control ownership.

`lib/growbox_clay_ui/` owns Clay layout, clipping, text measurement and monochrome rasterization. It is isolated as C++20 because the pinned Clay 0.14 header requires C++20. Its public boundary is growbox-owned and C++17-compatible; no `Clay_*` type crosses into normal `src/` headers.

The production application remains C++17. `CrowPanelDisplayService` owns the existing async worker and one persistent Clay scratch arena allocated in PSRAM. `CrowPanelSsd1680DisplayBackend` remains the sole owner of the fixed 4736-byte framebuffer and all panel hardware. The backend exposes mutable framebuffer storage only while a frame transaction is open; Clay may fill it but may not retain or replace it.

`DisplayAsyncTransaction`, generation matching, refresh confirmation and retry behavior remain in the growbox display layer. Slow e-ink waits and transfers remain outside the control hot path. Observer state advances only after a successful render/backend completion reaches `confirmRendered()`.

Navigation remains `DisplayNavigation`; Clay does not own sensor/output truth, control policy, safety state, RF transport or hardware.

Phase 4 narrowed partial refreshes to the mapped dirty SSD1680 RAM window while preserving the single backend-owned framebuffer and refresh owner. The dirty baseline advances only after a physically successful render, and hardware/controller reinitialization falls back to a full refresh.

Native button input remains a semantic observer-side input path. Phase 6 adds only a read-only four-page chooser: temporary menu selection is owned by `DisplayMenuState`, while committed page ownership remains `DisplayNavigation` / `DisplayRuntimeController`. No menu path owns control policy, outputs, persistence, RF transport or safety state.

Production display changes must be verified with `make build-crowpanel`, which composes the CrowPanel N8R8, Stage27 NimBLE, Stage27C, `climate-v6-real-inputs` and e-ink configuration. Generic `make build` is not evidence that the production CrowPanel display path compiles.

## Configuration source of truth

Committed operator configuration is owned by ESP through the existing configuration transaction and journal. Resolved runtime/build configuration is separately owned by CMake profiles under `config/` and exposed through generated `runtime/RuntimeBuildConfig.h`.

Production C++ must not reintroduce fallback `GROWBOX_*` default tables. Preprocessor definitions are retained only where compile-time preprocessing is actually required.

The canonical CrowPanel production build composes `config/idf/sdkconfig.defaults`, `sdkconfig.defaults.n8r8`, `sdkconfig.defaults.stage27` and `sdkconfig.defaults.stage27c` through `scripts/stage27c_crowpanel.sh`. The Stage27 overlay is required for the NimBLE host used by real BLE inputs.

## Climate-v6 controller core

M05: deterministyczne cele wieloparametrowe, kierunkowa ocena wentylacji, obserwowany trend temperatury i diagnostyka celów w istniejącym Process; bez modelu fizycznego, zmiany właścicieli wyjść lub aktywacji sprzętowej. [Checkpoint M05](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md).

`schemas/environment-controller.v6.json` and generated `ClimateContract.h` define the production climate-v6 controller contract. The portable core lives under `lib/environment_control/src/climate/`.

Within that core, `ClimatePolicy.*` owns stateless Rule request generation, capability arbitration, safety evaluation and request normalization. `ClimateRuntimeController.*` owns stateful trend/effective-action estimation, ML mode orchestration and reconciliation from execution truth. Keep these responsibilities separate; new Rule/safety policy should not be appended back into the runtime controller for convenience.

Current real-input composition retains Rule authority and ML Shadow; unqualified ML active remains disabled. The owner-confirmed complete target includes CO2 regulation and optional lighting. The existing scheduler owns normal lamp ON/OFF, climate-v6 44/6 already treats scheduled light level as ML context, and independent thermal Safety overrides lamp operation when necessary. ML learns lamp heat/coupled effects; no autonomous photoperiod/intensity optimization or new action contract solely for this requirement. See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md).

C2 offline implementation: bounded Inventory, NeutralClimateProfile and NeutralClimateProjection reuse the existing role selector, output plan, equipment mapping and schedule projection to supply enabled goals, selected measurements and capability/constraint masks to existing ClimateRuntimeController in host qualification. [C2 checkpoint](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md). C2 was offline evidence; subsequent neutral runtime integration is recorded in CURRENT_STATUS. Legacy per-goal links are compatibility data, not target flow. Preserve one owner and inference boundary; add bounded installation-state estimation and validated persistence consumed by that owner. Learn only from trustworthy execution evidence and fresh observations. Host replay and Kaggle offline training first. No new runtime owner or physical admission from this specification.

The broader v4 `schemas/environment-controller.json` / 128-feature / 15-output contract belongs to older simulator/tooling workflows and is not the production runtime contract. See `DATA_CONTRACT.md` for the distinction.

## Legacy isolation

Legacy controller/demo code remains available only through explicit `legacy` app mode. Production V6 targets do not compile the legacy controller ownership path by default.

`src/main.cpp` is an app-mode dispatcher; it does not own production control orchestration.

## Verification layers

- architecture/config ownership guards;
- focused portable regression tests;
- host C++ suites;
- Python scientific/replay tests where relevant;
- simulator/golden checks for UI work;
- canonical `make build-crowpanel` for production CrowPanel display work;
- other ESP-IDF profile builds/static analysis as appropriate;
- targeted Mac Local Agent or Linux Sandbox verification; GitHub Actions must not be invoked under current operator policy;
- hardware qualification only when a fresh physical executable claim is required.

Simulator/host/build PASS is software evidence, not physical acknowledgement.

Detailed source milestones are retained in [HISTORY.md](HISTORY.md) and the [final checkpoint](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-07-bloomml-documentation-freeze-handoff.md). This is a current owner/boundary specification, not a chronological work log.
