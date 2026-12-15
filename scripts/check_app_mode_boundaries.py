#!/usr/bin/env python3
"""The only device runtime is real-input; host research stays outside firmware."""

import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
top = (root / "CMakeLists.txt").read_text()
src = (root / "src/CMakeLists.txt").read_text()
env = (root / "lib/environment_control/CMakeLists.txt").read_text()
main = (root / "src/main.cpp").read_text()
errors = []
if top.count('set(GROWBOX_APP_MODE "climate-v6-real-inputs" CACHE STRING') != 1:
    errors.append("app-mode-default-not-project-owned")
if 'set(GROWBOX_VALID_APP_MODES "climate-v6-real-inputs")' not in top:
    errors.append("retired-runtime-selectable")
if 'set(ENV{GROWBOX_APP_MODE} "${GROWBOX_APP_MODE}")' not in top:
    errors.append("app-mode-not-exported-to-idf-components")
for name, text in (("src", src), ("environment_control", env)):
    if 'set(GROWBOX_APP_MODE "$ENV{GROWBOX_APP_MODE}")' not in text:
        errors.append(f"app-mode-component-bridge-missing:{name}")
for token in (
    "LegacyRuntime",
    "DummyEnvironmentSimulator",
    "SerialJsonProtocol",
    "ClimateV6FakeRuntime",
    "GROWBOX_APP_CLIMATE_V6_FAKE",
    "demo/",
):
    if token in main or token in src:
        errors.append(f"retired-runtime-in-firmware:{token}")
for token in (
    "src/EnvironmentController.cpp",
    "src/EnvironmentTypes.cpp",
    "src/FeatureEncoder.cpp",
    "src/ModelRuntime.cpp",
    "src/SafetySupervisor.cpp",
):
    if token in env:
        errors.append(f"host-research-in-device-build:{token}")
if main.count("runClimateV6RealInputRuntime();") != 1:
    errors.append("single-runtime-entry-missing")
if errors:
    print("APP_MODE_BOUNDARY_FAIL " + ",".join(errors), file=sys.stderr)
    raise SystemExit(1)
print("APP_MODE_BOUNDARY_PASS")
