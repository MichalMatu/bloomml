# BloomML

Autonomous ML-first environment controller for ESP32-S3: configure sensors, goals and equipment functions; jointly optimize feasible goals and learn installation response. [Product direction](docs/PRODUCT_DIRECTION.md) · [ML contract](docs/ML_FIRST_CONTRACT.md).

## Current state

CORE SIMPLIFICATION + RUNTIME UNLOCK OPEN (2026-12-14); C4 paused. Firmware 57db3aba installed by owner. Prior limited Shelly switching evidence is credited; ordinary panel control of Shelly and RF433 and durable configuration are not yet accepted. Target: local HTTP, Wi-Fi access boundary, no application admin login/proof/session, no public exposure, ESP-owned configuration. Rule authoritative, ML Shadow. [Current status](docs/CURRENT_STATUS.md) · [Next chat](docs/NEXT_CHAT.md) · [Roadmap](docs/PROJECT_ROADMAP.md).

One shared panel for Input, Targets, Output and existing SD history. Real independent Safety and OutputSupervisor remain. Local developer/serial and research v4/v5 surfaces are separate from the production climate-v6 controller; schemas are not interchangeable. See [configuration flow](docs/CONFIGURATION_FLOW.md), [architecture](docs/ARCHITECTURE.md), [native panel](docs/NATIVE_ADMIN.md) and [documentation map](docs/README.md).

Canonical branch: main; agent-control for Local Agent; gh-pages for publication. Historical evidence in Git; do not treat it as current product constraints.

## Core architecture

Target uses one joint adaptive ML decision owner, Rule fallback and independent Safety. Current deployment remains conservative:

- Rule is currently authoritative;
- ML currently runs only in Shadow until qualified for active authority;
- `OutputSupervisor` is the only normal configured physical-output owner;
- requested, resolved, transport-executed and physically observed output state are distinct;
- unavailable transport must never be presented as successful execution;
- the display is observer-only; the web UI edits configuration and requests actions through existing owners.

Portable climate logic lives under `lib/environment_control/`. Native ESP-IDF runtime/application code lives under `src/`. Browser UX lives under `web/`; simulation/ML tooling lives under `tools/ml/`.

## Display / Clay architecture

`vendor/litegraph_epd_port/` contains curated reference material from `MichalMatu/esp32s3_LiteGraph`. It is excluded from all builds.

Production application code remains C++17; pinned Clay 0.14 requires C++20 and is isolated under `lib/growbox_clay_ui/` with a Clay-free C++17-compatible public boundary. `lib/growbox_display_model/` contains the behavior-free semantic page DTO shared with the presenter.

Production ownership is unchanged by Clay integration:

- `CrowPanelDisplayService` owns the asynchronous worker and one persistent Clay scratch arena in PSRAM;
- `CrowPanelSsd1680DisplayBackend` owns the only 296x128 / 4736-byte framebuffer plus SPI/GPIO/controller access;
- Clay owns layout/rasterization only and receives temporary framebuffer access during an open transaction;
- navigation, refresh confirmation/retry, control and safety remain outside Clay.

For production display compilation use:

```bash
make build-crowpanel
```

That target builds the actual CrowPanel N8R8 + Stage27 NimBLE + Stage27C + `climate-v6-real-inputs` + e-ink path. Generic `make build` uses a different default app mode and is not sufficient evidence for CrowPanel display integration.

## Hardware

Target: ESP32-S3 CrowPanel 2.9-inch e-paper, N8R8 profile.

Authorized growbox serial device in current `AGENTS.md`: `/dev/cu.usbserial-110` (verify fresh Local Agent host state before any operation).
Never use `/dev/cu.usbserial-10`; do not use `/dev/cu.usbserial-1120` without explicit authorization.

Hardware references:

- `docs/IO_MAP.md`
- `docs/RF433_DEVICE_CODES.md`
- `docs/HARDWARE_BRINGUP_CHECKLIST.md`
- `docs/ESP32_S3_SERIAL_PORT_RESET.md`
- `docs/SHELLY_POWER_FEEDBACK.md`

## Firmware stack

- ESP-IDF 5.5.4
- ESP32-S3
- production application component: C++17
- isolated Clay 0.14 component: C++20
- CMake / CTest host tests
- deterministic safety/output supervision
- native SCD41/BLE/RTC/RF433 paths
- native SSD1680 e-ink runtime
- clang-format / clang-tidy / pre-commit quality gates

## Repository layout

```text
components/                 ESP-IDF/local components
config/                     board/runtime profiles
lib/environment_control/    portable climate controller
lib/growbox_display_model/  semantic display DTO
lib/growbox_clay_ui/        isolated Clay layout/raster component
schemas/                    production + research contracts
src/                        native ESP-IDF application/runtime
test/                       C++ host tests
tests/                      Python/tool tests
tools/                      ML/panel/sandbox/serial tooling
vendor/litegraph_epd_port/  read-only Clay/EPD donor snapshot
web/                        browser configurator/chamber UI
docs/                       documentation map + subsystem docs/history
```

See `docs/PROJECT_LAYOUT.md` for placement rules.

## Verification

Repository-only work should use `docs/SANDBOX_EXECUTION_FLOW.md`; Mac/USB/serial/flashing and physical-board evidence use Local Agent according to `AGENTS.md`.

For Clay/display production changes use host/display tests and `make build-crowpanel`. A successful host/simulator/firmware build is software evidence, not physical qualification.

## Documentation policy

Only current specifications, operational references, research material that still backs working tools, and compact history belong in `docs/`. Completed handoffs, temporary prompts and superseded audits stay in Git history.

## License

MIT. Vendored/upstream components retain their upstream notices.
