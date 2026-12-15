# BloomML

Standalone ESP32-S3 climate controller with a local HTTP panel for sensors, targets, equipment and SD history. Rule controls the device today. The ML-first target is a joint controller that learns the installation response and balances competing goals.

- [Product direction](docs/PRODUCT_DIRECTION.md) — intended operator experience.
- [Current status](docs/CURRENT_STATUS.md) — published source, installed firmware and device verification.
- [Documentation map](docs/README.md) — architecture, configuration, research and tests.

The [panel and API reference](docs/NATIVE_ADMIN.md) describes the published software. The [ML contract](docs/ML_FIRST_CONTRACT.md) defines the target behavior.

## Repository

- `src/`: native ESP-IDF 5.5.4 application (C++17).
- `lib/environment_control/`: portable controller; `lib/growbox_clay_ui/`: isolated C++20 Clay layout/raster; `lib/growbox_display_model/`: semantic display types.
- `web/`: React/shadcn shared UI; `tools/`: development/research tooling; `test/`, `tests/`: verification; `schemas/`: versioned production/research contracts.
- `vendor/litegraph_epd_port/`: read-only reference, excluded from builds.

ESP32-S3 CrowPanel 2.9 N8R8. Hardware identity, allowed serial port and scope: [AGENTS.md](AGENTS.md). Use `make build` (alias `make build-crowpanel`) for the production CrowPanel HTTP firmware, including the native panel and excluding the service console. Build does not install firmware; installation requires the existing qualified-image procedure. See [hardware I/O](docs/IO_MAP.md), [display](docs/DISPLAY_UI_PORT.md), [layout](docs/PROJECT_LAYOUT.md).

## Development

Source on main; agent-control for task state; gh-pages for publication. Reuse existing checks; see [AGENTS.md](AGENTS.md) and [verification](docs/README.md). A build is not physical qualification. Historical evidence remains in Git rather than active instructions.

MIT; vendored/upstream notices remain applicable.
