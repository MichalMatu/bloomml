if(NOT DEFINED GROWBOX_APP_MODE OR GROWBOX_APP_MODE STREQUAL "")
  set(GROWBOX_APP_MODE "$ENV{GROWBOX_APP_MODE}")
endif()
if(GROWBOX_APP_MODE STREQUAL "")
  message(FATAL_ERROR "GROWBOX_APP_MODE was not exported by the project root")
endif()

# The read-only networking slice is opt-in. The default firmware retains its
# existing component graph and crash diagnostics.
set(BLOOMML_SHELLY_REQUIRES "")
if("$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1")
  set(BLOOMML_SHELLY_REQUIRES esp_wifi esp_event esp_netif esp_http_client)
endif()

# Explicit one-pass diagnostic using the local HTTP station and existing read-only worker.
if(DEFINED ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR} AND NOT "$ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR}" STREQUAL "")
  if(NOT "$ENV{BLOOMML_LOCAL_HTTP}" STREQUAL "1"
      OR NOT IS_ABSOLUTE "$ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR}"
      OR NOT EXISTS "$ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR}/LocalShellyDiagnosticTargets.h")
    message(FATAL_ERROR "Local Shelly diagnostic requires locked HTTP and local target material")
  endif()
  list(APPEND BLOOMML_SHELLY_REQUIRES esp_http_client)
endif()

# Local HTTP panel uses the existing station and observer, not HTTPS.
if("$ENV{BLOOMML_LOCAL_HTTP}" STREQUAL "1")
  list(APPEND BLOOMML_SHELLY_REQUIRES esp_wifi esp_event esp_netif esp_http_server esp_http_client)
endif()

# Compile-only HTTP adapter; no runtime owner is instantiated.
if("$ENV{BLOOMML_LAB_NATIVE_HTTP_COMPILE}" STREQUAL "1")
  if(NOT "$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1")
    message(FATAL_ERROR "Native health adapter requires locked network profile")
  endif()
  list(APPEND BLOOMML_SHELLY_REQUIRES esp_http_server)
endif()

# Separate compile-only TLS profile; no server or credential owner is instantiated.
if("$ENV{BLOOMML_LAB_NATIVE_HTTPS_COMPILE}" STREQUAL "1")
  if(NOT "$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1")
    message(FATAL_ERROR "Native HTTPS requires locked network profile")
  endif()
  list(APPEND BLOOMML_SHELLY_REQUIRES esp_https_server)
endif()

idf_component_register(
  SRCS
    "main.cpp"
    "demo/protocol/HeapDiagnostics.cpp"
    "climate/application/ClimateIoAdapters.cpp"
    "climate/application/ClimateApplication.cpp"
    "climate/application/ClimateCompositeInput.cpp"
    "climate/application/ClimateSemanticOutput.cpp"
    "climate/rf433/ClimateRf433EndpointRegistry.cpp"
    "climate/rf433/Rf433OutputTransport.cpp"
    "climate/output/OutputStateStore.cpp"
    "climate/output/policy/OutputPolicyConfig.cpp"
    "climate/output/persistence/OutputPersistenceSchema.cpp"
    "climate/output/persistence/OutputPersistenceCoordinator.cpp"
    "climate/output/persistence/OutputPersistenceStore.cpp"
    "climate/output/persistence/OutputNvsBackend.cpp"
    "climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
    "climate/output/lifecycle/OutputLifecycleExecutor.cpp"
    "climate/output/control/OutputAutomationControl.cpp"
    "climate/output/control/OutputManualControl.cpp"
    "climate/output/control/OutputMaintenanceControl.cpp"
    "climate/output/lifecycle/OutputRuntimeLifecycleControl.cpp"
    "climate/output/OutputExecutionProjection.cpp"
    "climate/output/OutputExecutionTelemetry.cpp"
    "climate/output/policy/BinaryActuatorPolicy.cpp"
    "climate/output/supervisor/OutputSupervisorResolver.cpp"
    "climate/output/supervisor/OutputSupervisorExecutor.cpp"
    "climate/output/supervisor/ClimateOutputSupervisorSink.cpp"
    "climate/output/OutputBindings.cpp"
    "climate/output/LampSafety.cpp"
    "climate/runtime/diagnostics/Stage28eBreadcrumbs.cpp"
  INCLUDE_DIRS
    "."
    "demo"
  REQUIRES
    environment_control
    growbox_clay_ui
    esp_driver_usb_serial_jtag
    esp_timer
    heap
    json
    bt
    esp_driver_i2c
    esp_driver_gpio
    esp_driver_rmt
    esp_driver_uart
    nvs_flash
    sensirion_scd4x
    fatfs
    sdmmc
    esp_driver_spi
    esp_driver_sdspi
    wear_levelling
    mbedtls
    espcoredump
    ${BLOOMML_SHELLY_REQUIRES}
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic)

if(GROWBOX_APP_MODE STREQUAL "legacy")
  set(GROWBOX_APP_CLIMATE_V6_FAKE 0)
  set(GROWBOX_APP_CLIMATE_V6_REAL_INPUTS 0)
  target_sources(
    ${COMPONENT_LIB}
    PRIVATE
      "legacy/LegacyRuntime.cpp"
      "demo/DummyEnvironmentSimulator.cpp"
      "demo/SerialJsonProtocol.cpp"
      "demo/protocol/JsonLineWriter.cpp"
      "demo/protocol/ScenarioWireCodec.cpp"
      "demo/protocol/DecisionWireCodec.cpp"
      "demo/protocol/DiagnosticsWireCodec.cpp"
      "demo/protocol/StatusWireCodec.cpp"
  )
elseif(GROWBOX_APP_MODE STREQUAL "climate-v6-fake")
  set(GROWBOX_APP_CLIMATE_V6_FAKE 1)
  set(GROWBOX_APP_CLIMATE_V6_REAL_INPUTS 0)
  target_sources(
    ${COMPONENT_LIB}
    PRIVATE
      "climate/ClimateV6FakeRuntime.cpp"
      "climate/ClimateDeterministicFake.cpp"
      "climate/ClimateDiagnostics.cpp"
      "demo/protocol/JsonLineWriter.cpp"
  )
elseif(GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs")
  set(GROWBOX_APP_CLIMATE_V6_FAKE 0)
  set(GROWBOX_APP_CLIMATE_V6_REAL_INPUTS 1)
  target_sources(
    ${COMPONENT_LIB}
    PRIVATE
      "climate/ClimateV6RealInputRuntime.cpp"
      "climate/display/DisplayPresenter.cpp"
      "climate/display/DisplayMenu.cpp"
      "climate/display/input/DisplayButtonStateMachine.cpp"
      "climate/display/input/CrowPanelButtonInput.cpp"
      "climate/display/DisplayMonochromeRaster.cpp"
      "climate/display/DisplayDirtyRegion.cpp"
      "climate/display/Ssd1680FrameMapper.cpp"
      "climate/display/CrowPanelSsd1680DisplayBackend.cpp"
      "climate/display/CrowPanelDisplayService.cpp"
      "climate/runtime/core/RealInputRuntimeComposition.cpp"
      "climate/runtime/core/RealInputRuntimeCoordinator.cpp"
      "climate/runtime/core/RuntimeOutputTransport.cpp"
      "climate/runtime/telemetry/RuntimeOutputTelemetryLog.cpp"
      "climate/runtime/core/RuntimeCycleState.cpp"
      "climate/runtime/schedule/EuropeWarsawTime.cpp"
      "climate/runtime/schedule/ScheduleProfile.cpp"
      "climate/runtime/schedule/ScheduleIntentAdapter.cpp"
      "climate/runtime/profile/IpoProfileNvsJournal.cpp"
      "climate/runtime/profile/IpoProfileJsonDecode.cpp"
      "climate/runtime/RuntimeAdapters.cpp"
      "climate/runtime/telemetry/TelemetryReporter.cpp"
      "climate/runtime/diagnostics/RfDiagnostics.cpp"
      "climate/runtime/MaintenanceRfTransport.cpp"
      "climate/runtime/console/Stage28ServiceConsole.cpp"
      "climate/runtime/console/ServiceConsoleTextSink.cpp"
      "climate/runtime/console/Stage28ServiceConsoleOutputCommands.cpp"
      "climate/runtime/console/Stage28ServiceConsoleStorageCommands.cpp"
      "climate/runtime/console/Stage28ServiceConsoleSystemCommands.cpp"
      "climate/runtime/console/Stage28ServiceConsoleStatus.cpp"
      "climate/runtime/console/Stage28ServiceConsoleCommand.cpp"
      "climate/runtime/console/Stage28ServiceConsoleRouter.cpp"
      "climate/runtime/diagnostics/Stage28eLog.cpp"
      "climate/telemetry/Stage27LogFormat.cpp"
      "climate/storage/Stage27TelemetryLogger.cpp"
      "climate/storage/FileDurability.cpp"
      "climate/storage/SdStorageBackend.cpp"
      "climate/storage/FlashStorageBackend.cpp"
      "climate/storage/crowpanel/CrowPanelSdPrecondition.cpp"
      "climate/input/ble/BthomeV2Decoder.cpp"
      "climate/input/ble/Tp357Decoder.cpp"
      "climate/input/ble/BleClimateState.cpp"
      "climate/input/ble/BleClimateScanner.cpp"
      "climate/input/ble/BleDiscoveryRegistry.cpp"
      "climate/input/rtc/Ds3231Codec.cpp"
      "climate/input/i2c/NativeI2cBus.cpp"
      "climate/input/sensors/Scd41InsideSource.cpp"
      "climate/input/rtc/Ds3231ClockSource.cpp"
      "climate/rf433/Rf433ProtocolCodec.cpp"
      "climate/rf433/Rf433RmtLoopback.cpp"
      "climate/rf433/Rf433RmtFrameSender.cpp"
  )
else()
  message(FATAL_ERROR "Unsupported GROWBOX_APP_MODE: ${GROWBOX_APP_MODE}")
endif()

get_filename_component(GROWBOX_PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${GROWBOX_PROJECT_ROOT}/config/runtime/GrowboxRuntimeConfig.cmake")

set(GROWBOX_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GROWBOX_GENERATED_INCLUDE_DIR}/climate/runtime")
configure_file(
  "${CMAKE_CURRENT_LIST_DIR}/climate/runtime/RuntimeBuildConfig.h.in"
  "${GROWBOX_GENERATED_INCLUDE_DIR}/climate/runtime/RuntimeBuildConfig.h"
  @ONLY
)
target_include_directories(${COMPONENT_LIB} PRIVATE "${GROWBOX_GENERATED_INCLUDE_DIR}")
target_include_directories(
  ${COMPONENT_LIB}
  PRIVATE "${GROWBOX_PROJECT_ROOT}/lib/growbox_display_model/include"
          "${GROWBOX_PROJECT_ROOT}/lib/ipo_profile/src"
)

# Keep only switches that are intentionally consumed by the preprocessor. Runtime values are
# available exclusively through the generated RuntimeBuildConfig.h typed interface.
target_compile_definitions(
  ${COMPONENT_LIB}
  PRIVATE
    GROWBOX_APP_CLIMATE_V6_FAKE=${GROWBOX_APP_CLIMATE_V6_FAKE}
    GROWBOX_APP_CLIMATE_V6_REAL_INPUTS=${GROWBOX_APP_CLIMATE_V6_REAL_INPUTS}
    GROWBOX_STAGE28E_LOG_COMPILE_LEVEL=${GROWBOX_STAGE28E_LOG_COMPILE_LEVEL}
    GROWBOX_STAGE28E_BREADCRUMB_RESTART_SELFTEST=${GROWBOX_STAGE28E_BREADCRUMB_RESTART_SELFTEST}
)

# Explicit opt-in for real-input Lab Shadow only. Default builds remain Rule.
if(DEFINED ENV{BLOOMML_LAB_STAGE13_DIR} AND NOT "$ENV{BLOOMML_LAB_STAGE13_DIR}" STREQUAL "")
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs")
    message(FATAL_ERROR "Stage13 Lab Shadow requires the real-input runtime")
  endif()
  if(NOT EXISTS "$ENV{BLOOMML_LAB_STAGE13_DIR}/Stage13Weights.h")
    message(FATAL_ERROR "Generate the verified Stage13Weights.h first")
  endif()
  target_include_directories(${COMPONENT_LIB} PRIVATE "$ENV{BLOOMML_LAB_STAGE13_DIR}")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_STAGE13=1)
endif()

# Explicit isolated service build: no normal RF output authority.
if("$ENV{BLOOMML_LAB_RF_SERVICE}" STREQUAL "1")
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs")
    message(FATAL_ERROR "RF service requires real-input runtime")
  endif()
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_RF_SERVICE=1)
endif()

# Isolated commissioning boot, still compile-only until operator acceptance.
# Keep the ordinary HTTPS compile profile and normal firmware unchanged.
if("$ENV{BLOOMML_LAB_NATIVE_COMMISSIONING}" STREQUAL "1")
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs"
      OR NOT "$ENV{BLOOMML_LAB_NATIVE_HTTPS_COMPILE}" STREQUAL "1"
      OR NOT "$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1"
      OR "$ENV{BLOOMML_LAB_RF_SERVICE}" STREQUAL "1"
      OR "$ENV{BLOOMML_LAB_NATIVE_HTTP_COMPILE}" STREQUAL "1"
      OR GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED OR GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED
      OR GROWBOX_RF433_LOOPBACK_ENABLED OR GROWBOX_RF433_REMOTE_CAPTURE_ENABLED
      OR NOT GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED)
    message(FATAL_ERROR "Native commissioning requires isolated locked HTTPS/Shelly build")
  endif()
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_NATIVE_COMMISSIONING=1)
endif()

# Both profiles share the private local station provisioning, without a second event loop.
if("$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1" OR "$ENV{BLOOMML_LOCAL_HTTP}" STREQUAL "1")
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs"
      OR NOT CONFIG_ESP_COREDUMP_ENABLE_TO_NONE OR CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
      OR CONFIG_ESP_COREDUMP_ENABLE_TO_UART OR CONFIG_ESP_COREDUMP_CAPTURE_DRAM)
    message(FATAL_ERROR "Wi-Fi provisioning requires real-input mode and disabled crash capture")
  endif()
  target_sources(${COMPONENT_LIB} PRIVATE
    "climate/runtime/network/RuntimeWifiStation.cpp"
    "climate/runtime/network/RuntimeWifiProvisioningTask.cpp"
    "climate/runtime/network/RuntimeWifiNetworkClock.cpp")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_WIFI_PROVISIONING=1)
endif()

# Compile-only runtime integration gate. No credential ingress, worker instance
# or automatic authority is enabled by adding these sources.
if("$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1")
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs")
    message(FATAL_ERROR "Shelly read-only support requires the real-input runtime")
  endif()
  if(NOT CONFIG_ESP_COREDUMP_ENABLE_TO_NONE OR CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
      OR CONFIG_ESP_COREDUMP_ENABLE_TO_UART OR CONFIG_ESP_COREDUMP_CAPTURE_DRAM)
    message(FATAL_ERROR "Shelly read-only build requires disabled crash capture")
  endif()
  target_sources(${COMPONENT_LIB} PRIVATE
    "climate/runtime/network/ShellyReadOnlyHttp.cpp"
    "climate/runtime/network/ShellyReadOnlyWorker.cpp"
    "climate/output/transport/ShellyRpcCodec.cpp")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_SHELLY_READONLY=1)
endif()

if("$ENV{BLOOMML_LAB_NATIVE_HTTP_COMPILE}" STREQUAL "1")
  target_sources(${COMPONENT_LIB} PRIVATE "climate/runtime/admin/EspHealthServer.cpp")
endif()

if("$ENV{BLOOMML_LAB_NATIVE_HTTPS_COMPILE}" STREQUAL "1")
  if(NOT CONFIG_ESP_HTTPS_SERVER_ENABLE OR NOT CONFIG_MBEDTLS_TLS_SERVER
      OR NOT CONFIG_MBEDTLS_HAVE_TIME OR NOT CONFIG_MBEDTLS_HAVE_TIME_DATE
      OR CONFIG_ESP_TLS_SERVER_MIN_AUTH_MODE_OPTIONAL)
    message(FATAL_ERROR "Native HTTPS requires server TLS and mandatory certificate validity checks")
  endif()
  target_sources(${COMPONENT_LIB} PRIVATE
    "climate/runtime/admin/LocalPasswordVerifier.cpp"
    "climate/runtime/admin/LocalSessionCrypto.cpp"
    "climate/runtime/admin/SocketApi.cpp"
    "climate/runtime/admin/EspHttpsServer.cpp"
    "climate/runtime/admin/EspAdminHandler.cpp"
    "climate/runtime/admin/EspNativeAdmin.cpp")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_NATIVE_HTTPS_COMPILE=1)
  target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,bloomml_native_admin_link_probe")
  # Explicit compile-only asset qualification; no listener or runtime instance.
  if(DEFINED ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP} AND NOT "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}" STREQUAL "")
    if(NOT IS_ABSOLUTE "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}" OR NOT EXISTS "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}")
      message(FATAL_ERROR "Generate the native admin asset C++ file first")
    endif()
    target_sources(${COMPONENT_LIB} PRIVATE "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}")
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,bloomml_native_admin_assets")
    if("$ENV{BLOOMML_LAB_NATIVE_COMMISSIONING}" STREQUAL "1")
      target_sources(${COMPONENT_LIB} PRIVATE "climate/runtime/admin/NativeBootProvisioning.cpp")
      target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LAB_NATIVE_BOOTSTRAP=1)
    endif()
  endif()
endif()

# Local network setup: independent of TLS commissioning and physical writes.
if("$ENV{BLOOMML_LOCAL_HTTP}" STREQUAL "1")
  if(NOT GROWBOX_EINK_DISPLAY_ENABLED)
    message(FATAL_ERROR "Local HTTP network setup requires the physical e-ink display")
  endif()
  if(NOT GROWBOX_APP_MODE STREQUAL "climate-v6-real-inputs"
      OR "$ENV{BLOOMML_LAB_SHELLY_READONLY}" STREQUAL "1"
      OR "$ENV{BLOOMML_LAB_NATIVE_HTTP_COMPILE}" STREQUAL "1"
      OR "$ENV{BLOOMML_LAB_NATIVE_COMMISSIONING}" STREQUAL "1"
      OR "$ENV{BLOOMML_LAB_NATIVE_HTTPS_COMPILE}" STREQUAL "1"
      OR GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED OR GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED
      OR GROWBOX_RF433_REMOTE_CAPTURE_ENABLED
      OR NOT GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED)
    message(FATAL_ERROR "Local HTTP panel requires locked real-input runtime")
  endif()
  if("$ENV{BLOOMML_LOCAL_RF_MAINTENANCE}" STREQUAL "1")
    if(NOT "$ENV{BLOOMML_LAB_RF_SERVICE}" STREQUAL "1" OR NOT GROWBOX_RF433_LOOPBACK_ENABLED)
      message(FATAL_ERROR "Local RF maintenance requires explicit maintenance-only RF service")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LOCAL_RF_MAINTENANCE=1)
    target_sources(${COMPONENT_LIB} PRIVATE
      "climate/runtime/admin/SocketApi.cpp"
      "climate/runtime/admin/EspLocalRfSocketRequest.cpp")
  elseif("$ENV{BLOOMML_LAB_RF_SERVICE}" STREQUAL "1" OR GROWBOX_RF433_LOOPBACK_ENABLED)
    message(FATAL_ERROR "Ordinary local HTTP profile must remain RF locked")
  endif()
  if(NOT IS_ABSOLUTE "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}" OR NOT EXISTS "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}")
    message(FATAL_ERROR "Generate the native admin asset C++ file first")
  endif()
  target_sources(${COMPONENT_LIB} PRIVATE
    "climate/runtime/admin/EspLocalHttpPanel.cpp"
    "climate/runtime/admin/LocalSessionCrypto.cpp"
    "climate/runtime/admin/LocalPasswordVerifier.cpp"
    "climate/runtime/network/LocalWifiNvsStore.cpp"
    "$ENV{BLOOMML_NATIVE_ADMIN_ASSET_CPP}")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LOCAL_HTTP=1)
  target_sources(${COMPONENT_LIB} PRIVATE
    "climate/runtime/network/ShellyReadOnlyHttp.cpp"
    "climate/runtime/network/ShellyReadOnlyWorker.cpp"
    "climate/output/transport/ShellyRpcCodec.cpp")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LOCAL_SHELLY_DIAGNOSTIC=1)
  if(DEFINED ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR} AND NOT "$ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR}" STREQUAL "")
    target_include_directories(${COMPONENT_LIB} PRIVATE "$ENV{BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DIR}")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DEFAULTS=1)
  endif()
endif()
