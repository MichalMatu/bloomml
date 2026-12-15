# Isolated I2C diagnostic reference projects

Standalone ESP-IDF 5.5.4 projects for the CrowPanel ESP32-S3 wiring:
SDA GPIO21, SCL GPIO38, SCD41 0x62, DS3231 0x68. Modern driver and
legacy driver (100/50 kHz) variants. No normal output/safety layer:
build-only by default; physical output isolation and explicit operator
approval are mandatory for hardware testing. Never use full-project
flash or erase; preserve the verified product partition table and NVS.
Restore normal development operation by rebuilding and installing the current
qualified product source. These projects are not production
components.

2026-12-05 hardware evidence: both variants timed out on both devices
before module replacement. Product 4855a4e after replacement showed
6 fresh SCD41 samples, 64 RTC reads, zero read errors, trusted RTC,
both BLE sources, SD writes and no runtime overruns in a short capture.
Exact results are retained on agent-control:
la-bloomml-i2c-isolated-reference-ab-20261205-v1,
la-bloomml-i2c-legacy-reference-ab-20261205-v1,
la-bloomml-replaced-i2c-hardware-ble-display-audit-20261205-v1.
This is short hardware evidence, not long soak qualification.
