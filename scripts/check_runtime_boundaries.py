#!/usr/bin/env python3
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
bootstrap = (root / "src/climate/ClimateV6RealInputRuntime.cpp").read_text(encoding="utf-8")
coordinator = (root / "src/climate/runtime/core/RealInputRuntimeCoordinator.cpp").read_text(
    encoding="utf-8"
)
coordinator_header = (root / "src/climate/runtime/core/RealInputRuntimeCoordinator.h").read_text(
    encoding="utf-8"
)
composition = (root / "src/climate/runtime/core/RealInputRuntimeComposition.cpp").read_text(
    encoding="utf-8"
)
composition += (root / "src/climate/runtime/core/RealInputRuntimeComposition.h").read_text(
    encoding="utf-8"
)
transport = (root / "src/climate/runtime/core/RuntimeOutputTransport.cpp").read_text(
    encoding="utf-8"
)
runtime_adapters = (root / "src/climate/runtime/RuntimeAdapters.h").read_text(encoding="utf-8")
errors = []

for token in (
    "buildScheduleIntent",
    "buildLampSafetyEnvelope",
    "syncFromStateStore",
    "buildOutputExecutionTelemetry",
    "setCycleContext",
    ".application.tick",
):
    if token in bootstrap:
        errors.append(f"cycle-logic-leaked-to-bootstrap:{token}")

for token in (
    "RealInputRuntimeCoordinator coordinator",
    "coordinator.tick(loop_started_us)",
    '"climate/runtime/RuntimeBuildConfig.h"',
):
    if token not in bootstrap:
        errors.append(f"bootstrap-boundary-missing:{token}")

for token in (
    "buildScheduleIntent",
    "buildLampSafetyEnvelope",
    "services_.outputs.runtime_lifecycle.tick",
    "services_.outputs.maintenance_control.tick",
    "services_.outputs.supervisor_sink.setCycleContext",
    "services_.application.tick",
    "buildOutputExecutionTelemetry",
    "logOutputExecutionTelemetry",
):
    if token not in coordinator:
        errors.append(f"coordinator-cycle-step-missing:{token}")

# Boot, fault and automation transitions share one runtime lifecycle owner.
if coordinator.count("services_.outputs.runtime_lifecycle.tick(") != 1:
    errors.append("runtime-lifecycle-must-tick-once")
for name, content in (
    ("bootstrap", bootstrap),
    ("coordinator", coordinator),
    ("coordinator-header", coordinator_header),
    ("composition", composition),
):
    if "OutputAutomationControl" in content or "automation_control" in content:
        errors.append(f"retired-automation-owner:{name}")

for token in (
    "RealInputRuntimeInputServices",
    "RealInputRuntimeOutputServices",
    "RealInputRuntimeSupportServices",
):
    if token not in coordinator_header:
        errors.append(f"coordinator-domain-boundary-missing:{token}")

# Historical output command persistence must not re-enter the product runtime.
# Current IPO profile storage and verified configuration activation remain required.
for name, content in (
    ("bootstrap", bootstrap),
    ("coordinator", coordinator),
    ("coordinator-header", coordinator_header),
    ("composition", composition),
):
    for token in ("OutputPersistenceCoordinator", "syncFromStateStore"):
        if token in content:
            errors.append(f"retired-output-persistence:{name}:{token}")

if '"climate/runtime/core/RealInputRuntimeComposition.h"' in coordinator_header:
    errors.append("coordinator-depends-on-composition-owner")

for token in (
    "RuntimeOutputOwner::RuntimeOutputOwner",
    "OutputSupervisorResolver",
    "OutputSupervisorExecutor",
    "ClimateOutputSupervisorSink",
):
    if token not in composition:
        errors.append(f"composition-owner-missing:{token}")

# Production must never erase the default NVS partition during bootstrap.
if "nvs_flash_erase(" in composition or "nvs_flash_erase(" in bootstrap:
    errors.append("runtime-nvs-destructive-recovery")
if "const bool production_neutral_apply = nvs_ready;" not in bootstrap:
    errors.append("runtime-nvs-failure-admission-fence-missing")

if "RuntimeOutputTransport::send" in composition:
    errors.append("transport-implementation-leaked-to-composition")

for token in (
    "TransportStatus::NotAttempted",
    "TransportError::Unavailable",
    "!execution_status_.transport_available",
):
    if token not in transport:
        errors.append(f"locked-transport-truth-contract-missing:{token}")

locked_block = transport.split("if (!execution_status_.transport_available)", 1)
if len(locked_block) != 2:
    errors.append("locked-transport-guard-missing")
else:
    locked_body = locked_block[1].split("}", 1)[0]
    if "TransportStatus::Completed" in locked_body:
        errors.append("locked-transport-fabricates-completed")

for token in (
    "productionRuntimeConfig()",
    "ClimatePolicyMode::Rule",
    "allow_unqualified_ml_active = false",
    "static_assert(productionRuntimeConfig().mode",
):
    if token not in runtime_adapters:
        errors.append(f"production-rule-authority-fence-missing:{token}")

for relative, forbidden in {
    "lib/environment_control/src/climate/ClimateControlLoop.h": ("ClimateRuntimeController",),
    "lib/environment_control/src/climate/ClimateIoPorts.h": (
        "ClimateRuntimeController",
        "ClimateControlLoop",
    ),
    "lib/environment_control/src/climate/ClimateProcess.h": (
        "ClimateRuntimeController",
        "ClimateIoPorts",
    ),
    "src/climate/application/ClimateInputContracts.h": (
        "ClimateIoAdapters",
        "ClimateRuntimeController",
        "OutputTransport",
    ),
    "src/climate/application/ClimateSemanticOutput.h": (
        "ClimateIoAdapters",
        "ClimateCompositeInput",
        "ClimateRuntimeController",
    ),
    "src/climate/runtime/core/RealInputRuntimeCoordinator.cpp": (
        "BleClimateScanner.h",
        "Ds3231ClockSource.h",
        "sampleTp357",
    ),
}.items():
    content = (root / relative).read_text(encoding="utf-8")
    for token in forbidden:
        if token in content:
            errors.append(f"ipo-implementation-coupling:{relative}:{token}")

# A disabled or failed UART service must not gate normal Wi-Fi or the cycle.
if "kServiceConsoleEnabled && wifi_provisioning.begin()" in bootstrap:
    errors.append("wifi-provisioning-depends-on-console")
if "Stage28ServiceConsole* service_console{nullptr};" not in coordinator_header:
    errors.append("console-must-be-optional")
if "if (services_.support.service_console != nullptr)" not in coordinator:
    errors.append("console-poll-must-be-conditional")
if "{active_service_console, rf_diagnostics" not in bootstrap:
    errors.append("console-readiness-not-used-for-optional-service")

# The serial diagnostic is an observer of the SCD41 measurement cache.
# Telemetry may still poll when the normal Process input path was skipped.
console = (root / "src/climate/runtime/console/Stage28ServiceConsoleSystemCommands.cpp").read_text(
    encoding="utf-8"
)
if "scd41_.sample(" in console or "scd41_.cachedSample(" not in console:
    errors.append("scd41-console-must-observe-cache")

if errors:
    print("RUNTIME_BOUNDARY_FAIL " + ",".join(errors), file=sys.stderr)
    raise SystemExit(1)
print("RUNTIME_BOUNDARY_PASS")
