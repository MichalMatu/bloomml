# BloomML

Autonomous ML-first environment controller for ESP32-S3: configure sensors, goals and equipment functions; jointly optimize feasible goals and learn installation response. [Target contract](docs/ML_FIRST_CONTRACT.md). Current deployed Rule/Shadow remains locked.

## Current state

Current 2026-12-10: local HTTP read-only MVP, live sensor/status panel, Wi-Fi setup and Shelly metering are implemented. The installed locked firmware is 1359eea23b5cdde5771f837d5aa490ce40cc0b9b (nominal BLE scan duty 90%); later UX energy-formatting changes are source-only. M01–M06, UX3 technical cleanup, TL08 and stabilization are CLOSED_SCOPED; H0 PASS, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED. Backend convergence and adaptive ML qualification are the priority; UX paused. Historical HTTPS commissioning and physical output authority remain separate and unadmitted. See [current status](docs/CURRENT_STATUS.md) and [handoff](docs/NEXT_CHAT.md).

Clay display Phases 1-6 are integrated, including dirty-region partial transfer, native button input and a read-only four-page chooser; outstanding physical qualification is not a software integration failure. The C++20 Clay 0.14 renderer writes into the single SSD1680 backend-owned framebuffer behind the existing asynchronous display transaction.

**Operator IPO v2 draft:** [single flow and capability matrix](docs/CONFIGURATION_FLOW.md) · [v2 schema](schemas/device-profile.v2.schema.json). Browser `/` now supports variable device/driver instances, prioritized signals, processes, outputs and links. v1 preserved `/lab/profile-v1`, research v5 `/lab/v5`, 3D geometry `/chamber-3d`. **No physical v2 apply is authorized.** NVS stored/active readback is diagnostic-only; production activation remains closed.

Canonical source branch: `main` for product code and offline research. The former `research/simulator-fidelity-kaggle-20261103` history was merged in full without enabling experimental MPC on hardware. Keep `agent-control` for Local Agent and `gh-pages` for publication.

**Product direction:** Input (Inside/Outside), selectable Targets, Output functions, autonomous joint ML optimization and installation learning; no manual climate links in the target flow. Today `tools/panel/` is a local **v4 demo/serial** panel, `web/` offers an **IPO v2 operator draft** on `/`, separate v1/v5 research routes and a geometric 3D preview, while production firmware uses **climate-v6**. These schemas are not interchangeable. See [product direction](docs/PRODUCT_DIRECTION.md), [audit ledger](docs/AUDIT_STATUS.md) and [next-chat handoff](docs/NEXT_CHAT.md).

Read first:

- `docs/README.md` — documentation map;
- `docs/CURRENT_STATUS.md` — active baseline and next work;
- `docs/ARCHITECTURE.md` — runtime ownership/safety boundaries;
- `docs/PROJECT_ROADMAP.md` — ordered product work;
- `docs/NATIVE_ADMIN.md` — current native admin and isolated commissioning contract.
- `docs/TEST_LAB.md` — software, replay and hardware evidence boundaries.
- `docs/DISPLAY_UI_PORT.md` — display/Clay port contract.

## Core architecture

Target uses one joint adaptive ML decision owner, Rule fallback and independent Safety. Current deployment remains conservative:

- Rule is currently authoritative;
- ML currently runs only in Shadow until qualified for active authority;
- `OutputSupervisor` is the only normal configured physical-output owner;
- requested, resolved, transport-executed and physically observed output state are distinct;
- unavailable transport must never be presented as successful execution;
- the display/UI is observer-only.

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

Authorized growbox serial device in current `AGENTS.md`: `/dev/cu.usbserial-130` (verify fresh Local Agent host state before any operation).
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
