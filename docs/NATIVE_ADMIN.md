# Native controller administration

The ESP32 serves the React/shadcn panel over HTTP in AP, STA and AP+STA modes. Any client that can reach the panel can configure the controller and submit normal output commands. Keep it on a trusted local network. A factory-fresh recovery AP starts open and has a password setting separate from the router password.

The ordinary local HTTP firmware build excludes the UART service command implementation by default. Wi-Fi setup, profile restore and the control loop do not require console readiness. Explicit service profiles retain the console. Standalone physical boot remains a separate acceptance check.

## Panel

- **Input, Targets, Output** edit the ESP configuration. Add, edit submission, removal and assignment changes directly invoke the ESP transaction; Targets save on form submission. The ESP validates and journals each accepted change in NVS. No global Save or dirty configuration. A new browser client reads the saved record. See [configuration flow](CONFIGURATION_FLOW.md).
- **Output** sends per-device OFF/AUTO/ON through OutputSupervisor. It applies independent Safety, dwell, endpoint identity and lifecycle checks. An RF send records transmission. Startup and transition OFF use qualified supervisor transmission; no manual RF433 OFF confirmation is required and physical relay state remains unknown. Shelly identity is discovered automatically and verified before admission, independently of the observed relay ON/OFF state. No manual local OFF prerequisite; the existing supervisor owns commands and correlated readback.
- **Network** shows and updates network mode, credentials and time settings through the local panel from AP or LAN while the recovery AP is ready.
- **Processing** shows controller decisions and their inputs. Rule remains authoritative and ML runs in Shadow. See [ML contract](ML_FIRST_CONTRACT.md).
- **Datalogger** shows live measurements and reads retained SD sessions through paged NDJSON. The browser exports a session or the archive up to 32 MiB. An archive export can span multiple SD reads while logging continues.

## HTTP API

| Route | Responsibility |
| --- | --- |
| `GET /api/v1/configuration` | Read the saved configuration record and `X-BloomML-Configuration-Generation`. |
| `POST /api/v1/configuration` | Submit a configuration change using the current generation. |
| `POST /api/v1/output/control` | Send a per-device command checked against boot, configuration, endpoint, lifecycle and revision. |
| `GET /api/v1/status`, `GET /api/v1/shelly` | Read runtime and Shelly observations. |
| `GET /api/v1/network`, `POST /api/v1/network/config` | Read network state and submit settings. |
| `GET /api/v1/history/recent` | Read recent data, session catalog and older pages with `X-BloomML-History-Cursor`. |
| `GET /api/v1/release` | Read firmware Git SHA, frontend fingerprint and package identity. |

Browser writes use the panel origin. Request handling and SD access stay outside the one-second control loop. See [current status](CURRENT_STATUS.md) for deployment evidence and [test lab](TEST_LAB.md) for device verification.
