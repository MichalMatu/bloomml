# Project layout

Use `docs/README.md` for documentation navigation and `CURRENT_STATUS.md` for active work.

```text
.
├── README.md
├── AGENTS.md
├── Makefile
├── CMakeLists.txt
├── config/                     # board/runtime/IDF profiles
├── profiles/                   # example user/controller profiles
├── schemas/                    # device profiles v1/v2 + climate-v6 inference + research contracts
├── docs/                       # current docs, research references, compact history
├── reports/                    # committed ML/model evaluation artifacts
├── tools/                      # host, ML, panel and sandbox tooling
├── scripts/                    # quality/config/runtime guards and helpers
├── examples/
├── third_party/
├── vendor/
│   └── litegraph_epd_port/     # read-only Clay/EPD donor snapshot; not built
├── web/                        # browser configurator/chamber UI
├── lib/
│   ├── ipo_profile/            # bounded C++17 graph and symbolic arbiter; graph linked into real-input
│   ├── environment_control/    # portable climate-v6 controller core
│   ├── growbox_display_model/  # neutral C++17 semantic display page DTO
│   └── growbox_clay_ui/        # isolated C++20 Clay layout/raster component
├── components/                 # ESP-IDF components, including growbox_clay_ui wrapper
├── src/
│   ├── main.cpp                # single production boot entry
│   └── climate/
│       ├── application/
│       ├── display/            # presenter/async transaction/SSD1680/service
│       ├── input/
│       ├── native/
│       ├── output/
│       ├── rf433/
│       ├── runtime/
│       │   ├── admin/          # local HTTP panel, API and bounded mailboxes
│       │   ├── console/        # explicit local diagnostics/maintenance requests
│       │   ├── core/           # runtime composition, lifetime and tick orchestration
│       │   ├── diagnostics/    # diagnostics only
│       │   ├── network/        # Wi-Fi and Shelly transport/evidence
│       │   ├── profile/        # profile decode, journal/activation orchestration
│       │   ├── schedule/       # schedule adapters
│       │   └── telemetry/      # reporting/log projection
│       ├── storage/
│       └── telemetry/
├── test/                       # portable/host C++ tests
└── tests/                      # Python/tooling tests
```

## Development domains (logical ownership, no directory migration)

| Domain | Existing roots | Responsibility |
| --- | --- | --- |
| Product | src/climate/, lib/, components/, native web entry, config/, production schemas | Runtime, portable contracts, firmware and product UI. Classify shared helpers and research/legacy profiles by their actual build and entrypoint, not by parent directory alone. |
| Research Lab | tools/ml/, notebooks/, docs/simulator/, reports/ (research evidence), web research v5 and chamber preview | Offline physics, simulation, model development and reproducible experiments; no output authority. |
| Test Lab | test/, tests/, test/lab/ | Host, simulation, replay and separately admitted hardware verification; tests may consume Product and Research Lab contracts. |
| Quality & Tooling | scripts/, Makefile, tools/sandbox/, docs/ | Environment, gates, diagnostics, evidence and work protocol; no runtime dependency. |

Directory-level ownership does not change existing artifact admission, generated asset provenance, vendor boundaries or shared typed contracts. See [ARCHITECTURE.md](ARCHITECTURE.md) for dependency rules.

## UI and research ownership

- `tools/panel/`: historical local **demo/serial** panel for archived v4 research firmware, not the current ESP device or a safe remote server. Keep default loopback binding and do not expose it to untrusted networks.
- `web/`: the development configurator serves the IPO v2 editor at `/`, research v5 at `/lab/v5` and geometry at `/chamber-3d`. The native bundle is served at `/` on ESP and `/native-admin.html` in Vite.
- `src/climate/display/`: physical e-ink observer/navigation, never control or output authority.
- `tools/ml/` on `main`: research physics/MPC/Kaggle; no production runtime dependency or output authority.
- `docs/ML_FIRST_CONTRACT.md`: canonical product target; reuse existing portable climate/profile owners for neutral compilation and bounded local adaptation, no second engine. `docs/PRODUCT_DIRECTION.md` explains the operator flow.

## Runtime boundary map

- `lib/environment_control/src/climate/ClimatePolicy.*`: stateless Rule/arbitration/safety policy;
- `lib/environment_control/src/climate/ClimateRuntimeController.*`: stateful trends/ML/execution reconciliation;
- `ClimateV6RealInputRuntime.cpp`: bootstrap, conditional service composition and outer runtime loop; oversized hotspot, not a new domain owner;
- `runtime/core/RealInputRuntimeComposition.*`: ownership/lifetime wiring;
- `runtime/core/RealInputRuntimeCoordinator.*`: cycle orchestration;
- `runtime/core/RuntimeOutputTransport.*`: transport truth boundary;
- `runtime/telemetry/*`: telemetry;
- `output/*`: configured-output ownership/policy/execution;
- `rf433/*`: policy-free RF transport;
- `display/*`: observer-only e-ink presentation, async transaction/service and native SSD1680 ownership.

Do not move climate policy into transport, direct configured-output writes into runtime/console code, or control ownership into display/UI code.

## Native administration boundary

- `EspLocalHttpPanel` serves the native bundle and local API. `ServerOwner`
  handles listener lifecycle. The [panel reference](NATIVE_ADMIN.md) describes
  provisioning conditions and API routes.
- RuntimeWifiStation is the sole driver/event owner; RuntimeWifiProvisioningTask
  serializes boot, trial, retry, scan and NVS operations in the local HTTP
  profile. LocalWifiNvsStore owns the versioned Wi-Fi-only records. The
  historical one-shot station profile remains separate by build flag.
  RuntimeWifiNetworkClock.cpp implements the existing provisioning owner's SNTP
  methods and bounded clock mailbox; no second owner/task.
- Stage28ServiceConsoleStatus.cpp owns the existing read-only status formatting
  and stack/heap diagnostics implementation; SystemCommands retains routing,
  sensor/RF/RTC command handlers. No new console owner or protocol.
- The e-ink observer receives only a local display projection of AP credentials,
  never the telemetry log or LAN API. The web Network page composes the
  existing shadcn controls and app-chrome; no page-local styling.

- In the isolated service-console profile, SocketHttpMailbox transfers bounded requests to the existing maintenance
  owner; SocketMaintenanceBridge calls before/after its single existing tick.
- Lab-only OutputMaintenanceControl owns maintenance lifecycle, request state and raw
  dispatch. serviceRaw separates dispatch/polling from cycle orchestration;
  socketBindingMatches is the one transport-admission predicate reused at
  request and dispatch. No second owner, task, queue or allocation.
- Network/Shelly code supplies identity/relay evidence and transport results,
  never climate policy. Readback is not independent physical feedback.
- Native panel assets are immutable firmware resources. The ESP owns persisted configuration. Browser forms keep temporary edits through `web/src/hooks/use-ipo-draft.ts` and load the saved record on startup.

## Frontend module ownership

- `web/src/pages/ipo-setup-page.tsx` owns the single draft profile, selectors, import/export orchestration and section composition; `components/ipo-editor/` owns six draft section views and small shared selection primitives. Native navigation uses standalone sections with canonical labels in `config/ipo-sections.ts`; the research root retains tabs. `domain/ipo-draft-graph.ts` owns pure offline graph transformations, tested independently; no activation or control authority.
- `web/src/pages/native-network-page.tsx` owns polling, request lifecycle and form state; `components/native-network/` owns status, internet-time, Wi-Fi and AP-password presentation.
- `web/src/pages/native-admin-preview.tsx` owns navigation and observation lifecycle. `components/native-admin/` owns Dashboard, read-only Diagnostics, local inventory presentation and shared status cards. The shared app-chrome dashboard shell owns grouped navigation and mobile focus restoration.
- Shared design primitives and layout tokens remain in `components/ui/`, `components/app-chrome/` and the existing global theme. No feature-level styling. Domain must not depend on pages/components; components must not depend on pages. `config/module-boundaries.test.ts` enforces these directions and local TS dependency cycles in the existing web gate; `config/ui-consistency.test.ts` enforces the design surface.

## Test placement

- test/host/CMakeLists.txt registers C++ host targets; test/test_* holds
  subsystem fixtures, test/lab/ virtual HIL/scenario and real-model fixtures,
  and test/lab/esp32/ the separate benchmark application.
- tests/ holds Python fixtures, tools/ offline replay and local sender;
  web/ has browser unit/type/lint/build checks.
- Test Lab uses an explicit isolated build cache and named CTest sets. See
  TEST_LAB.md for variants. No hardware activity is inferred from host PASS.

## BLE diagnostic ownership

The scanner owns the advertisement state and mutex. Telemetry reads both
measurements and their packet counters in one bounded diagnostic snapshot,
rather than eight independent lock acquisitions. The temporary snapshot
is local to the observer; no new cache, task or output authority exists.
A lock failure leaves both samples invalid and counters unavailable (zero
in the existing wire format). The independent LampSafety path is unchanged.

## SCD41 acquisition and observation

The SCD41 driver owns acquisition, measurement freshness and recovery.
Repeated active sampling with the same runtime tick reuses its existing
measurement; failed and not-ready polls are also coalesced. The console
observes the cache without I2C or recovery. Telemetry may request an active
sample if the Process input path was skipped; the driver suppresses a
second poll at the same timestamp. No new measurement buffer or task.

## Configuration boundary

Board/runtime defaults live under `config/` and are resolved by CMake. Production C++ consumes generated typed `RuntimeBuildConfig.h`; do not add duplicate fallback tables in source files.

The canonical production build is `make build`. Product ELF and binary reside in `build/idf-gate-production-http`. Manual serial monitoring requires an explicit authorized port and an existing product ELF; it does not install firmware. The shared `scripts/build_product.sh` generates verified native admin assets, invokes the existing CrowPanel HTTP launcher and checks that no service-console sources are compiled. Publication uses the same entrypoint. Historical firmware entrypoints are archived; host research/test code remains. For installation on the permanently designated unloaded bench, use the single Makefile flash target. No separate socket preflight or repeated operator attestation. Follow [AGENTS.md](../AGENTS.md); physical output qualification remains separate. Run `make flash PORT=/dev/cu.usbserial-110 REPORT=build/quality-<run-id>` with the actual current PASS report directory. It verifies clean source, image, installed partition layout and board identity; it writes only the application and verifies readback. Live acceptance is separate. Board tests never implicitly flash.

## Clay/display-port placement

The production-integrated Clay implementation lives in `lib/growbox_clay_ui/` and remains separate from the normal C++17 application boundary. Its public API uses growbox-owned Clay-free structs; `Clay_*` types stay private to the C++20 component.

The shared semantic page contract lives in `lib/growbox_display_model/`. It is deliberately header-only and C++17-compatible, and currently contains only `DisplayLine` / `DisplayPageModel`. It must not acquire navigation, snapshot derivation, refresh policy, rendering, hardware or control responsibilities.

`components/growbox_clay_ui/` is only the ESP-IDF build adapter around `lib/growbox_clay_ui/`; it is not another UI/domain owner.

Production rendering flows from the semantic page model through Clay into the single framebuffer owned by `CrowPanelSsd1680DisplayBackend`. `CrowPanelDisplayService` owns the async worker and the persistent Clay PSRAM arena. Do not add a second framebuffer, worker, refresh transaction or navigation owner.

`vendor/litegraph_epd_port/` remains immutable/reference-only and excluded from builds.

Phase 4 dirty-region work belongs at the rendering/refresh-planning boundary. If it requires a new shared type, extract only the smallest stable data contract; do not introduce a reverse dependency from `lib/growbox_clay_ui/` into application/runtime ownership.

## Where new work belongs

| Work | Location |
| --- | --- |
| Portable climate behavior | `lib/environment_control/src/climate/` |
| Hardware/runtime orchestration | `src/climate/runtime/`, `src/climate/input/`, `src/climate/native/` |
| Output ownership/policy | `src/climate/output/` |
| RF433 transport/protocol | `src/climate/rf433/` |
| Display presenter/transaction/backend/service | `src/climate/display/` |
| Shared semantic display page DTO | `lib/growbox_display_model/` |
| Clay layout/raster/host simulator | `lib/growbox_clay_ui/` |
| ESP-IDF Clay build adapter | `components/growbox_clay_ui/` |
| Clay donor/reference material | `vendor/litegraph_epd_port/` |
| Runtime/board configuration | `config/` |
| Host analysis / ML / sandbox | `tools/` |
| Frontend/chamber UX | `web/` |
| Contracts | `schemas/` |
| Current docs/history/research refs | `docs/` |

## Growth rule

New independent responsibilities should get a focused module under the owning subsystem instead of being appended to a central coordinator/controller for convenience. See `AGENTS.md` for the architecture gate and current oversized-file watchlist.
