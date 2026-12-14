# BloomML

Standalone ML-first ESP32-S3 climate controller: configure sensors, targets and equipment; one coupled controller learns installation response, chooses feasible compromises automatically and optimizes operation.

- [Product direction](docs/PRODUCT_DIRECTION.md) — intended operator experience.
- [Current status](docs/CURRENT_STATUS.md) — verified source, installed image, accepted scope and blockers.
- [Documentation map](docs/README.md) — architecture, configuration, research and tests.

One shared local HTTP panel for Input, Targets, Output, observer-only Processing and full retained SD Datalogger access/export (target). The target uses ML-primary decisions with Rule fallback and independent Safety; deployed Rule remains authoritative and ML Shadow until qualified. One OutputSupervisor owns configured output execution; commands, transport results and physical observations remain distinct.

## Repository

- `src/`: native ESP-IDF 5.5.4 application (C++17).
- `lib/environment_control/`: portable controller; `lib/growbox_clay_ui/`: isolated C++20 Clay layout/raster; `lib/growbox_display_model/`: semantic display types.
- `web/`: React/shadcn shared UI; `tools/`: development/research tooling; `test/`, `tests/`: verification; `schemas/`: versioned production/research contracts.
- `vendor/litegraph_epd_port/`: read-only reference, excluded from builds.

ESP32-S3 CrowPanel 2.9 N8R8. Hardware identity, allowed serial port and scope: [AGENTS.md](AGENTS.md). Use `make build-crowpanel` for the actual display/real-input profile, not a generic build. See [hardware I/O](docs/IO_MAP.md), [display](docs/DISPLAY_UI_PORT.md), [layout](docs/PROJECT_LAYOUT.md).

## Development

Source on main; agent-control for task state; gh-pages for publication. Reuse existing checks; see [AGENTS.md](AGENTS.md) and [verification](docs/README.md). A build is not physical qualification. Historical evidence remains in Git rather than active instructions.

MIT; vendored/upstream notices remain applicable.
