#include "climate/ClimateV6RealInputRuntime.h"
#ifdef BLOOMML_LOCAL_HTTP
#include <esp_attr.h>
#include <esp_memory_utils.h>
#endif
#include "IpoBoardAdmission.h"

#include "climate/application/ClimateApplication.h"
#include "climate/application/ClimateCompositeInput.h"
#include "climate/display/CrowPanelDisplayService.h"
#include "climate/display/DisplayTelemetryObserver.h"
#include "climate/display/input/CrowPanelButtonInput.h"
#include "climate/input/ConfiguredClockSource.h"
#include "climate/input/ble/BleClimateScanner.h"
#include "climate/input/i2c/NativeI2cBus.h"
#include "climate/input/rtc/Ds3231ClockSource.h"
#include "climate/input/sensors/Scd41InsideSource.h"
#include "climate/output/OutputBindings.h"
#include "climate/runtime/RuntimeAdapters.h"
#include "climate/runtime/RuntimeBuildConfig.h"
#include "climate/runtime/admin/CycleSnapshotMailbox.h"
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/input/rtc/NetworkClockSample.h"
#include "climate/runtime/admin/EspLocalHttpPanel.h"
#endif
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DEFAULTS
#include "LocalShellyDiagnosticTargets.h"
#endif
#include "climate/runtime/network/LocalShellyDiagnostic.h"
#include "climate/runtime/profile/RuntimeNeutralActivationGate.h"
#endif
#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
#include "climate/runtime/admin/NativeCommissioningMaterial.h"
#include "climate/runtime/network/ShellyReadOnlyWorker.h"
#include <optional>
#endif
#include "climate/runtime/console/Stage28ServiceConsole.h"
#include "climate/runtime/core/RealInputRuntimeComposition.h"
#include "climate/runtime/core/RealInputRuntimeCoordinator.h"
#include "climate/runtime/diagnostics/Stage28eLog.h"
#include "climate/runtime/diagnostics/Stage28ePlatformDiagnostics.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include "climate/runtime/profile/IpoProfileNvsJournal.h"
#include "climate/runtime/telemetry/TelemetryReporter.h"

#include <esp_err.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdint>
#include <cstdio>

namespace growbox::app::climate_io {
namespace {

constexpr char kTag[] = "climate_stage27";
constexpr std::uint64_t kTickIntervalMs = 1'000U;

} // namespace

#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
[[noreturn]] void runClimateV6RealInputRuntime(
    const runtime::admin::NativeCommissioningMaterial* commissioning) noexcept {
#else
[[noreturn]] void runClimateV6RealInputRuntime() noexcept {
#endif
  static runtime::RuntimeNvsOwner nvs_owner;
  const bool nvs_ready = nvs_owner.begin();
  if (!nvs_ready) {
    ESP_LOGE(kTag,
             "NVS initialization failed err=%ld; data preserved, BLE and output admission disabled",
             static_cast<long>(nvs_owner.lastError()));
  } else if (nvs_owner.erasedOnRecovery()) {
    ESP_LOGW(kTag, "NVS partition was erased during recovery; durable state reset to defaults");
  }

  native::NativeI2cBus i2c(runtime_config::kI2cSdaGpio, runtime_config::kI2cSclGpio);
  const bool i2c_ready = i2c.begin() == ESP_OK;
  const esp_err_t scd41_probe = i2c_ready ? i2c.probe(0x62U) : ESP_ERR_INVALID_STATE;
  const esp_err_t rtc_probe = i2c_ready ? i2c.probe(0x68U) : ESP_ERR_INVALID_STATE;
  ESP_LOGI(kTag, "I2C probe: scd41_0x62=%s ds3231_0x68=%s", esp_err_to_name(scd41_probe),
           esp_err_to_name(rtc_probe));

  native::Scd41InsideSource scd41;
  native::Ds3231ClockSource clock;
  native::BleClimateScanner ble;
  const bool scd41_ready = i2c_ready && scd41.begin(i2c);
  const bool rtc_ready = i2c_ready && clock.begin(i2c);
  const bool ble_ready =
      nvs_ready && ble.begin(runtime_config::kBleTp357Mac, runtime_config::kBleXiaomiMac);

  static runtime::RuntimeIoOwner io_owner;
  const auto& storage_config = io_owner.storageConfig();
  auto& storage_logger = io_owner.storageLogger();
  const bool storage_enabled = storage_config.sd_enabled || storage_config.flash_fallback_enabled;
  const bool storage_logger_ready =
      storage_enabled && storage_logger.begin(runtime_config::kFirmwareGitSha);
  auto& rf_diagnostics = io_owner.rfDiagnostics();
#if defined(BLOOMML_LOCAL_HTTP) && !defined(BLOOMML_LAB_RF_SERVICE) &&                             \
    !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  const bool rf_ready = io_owner.beginRf(true);
#else
  const bool rf_ready = io_owner.beginRf();
#endif

  // Only the compiled Mint graph is admitted; no external apply or new driver.
  static const ::growbox::ipo::Graph ipo_reference =
      ::growbox::ipo::makeCrowPanelMintReferenceGraph();
#if defined(BLOOMML_LOCAL_HTTP) && !defined(BLOOMML_LAB_RF_SERVICE) &&                             \
    !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  static const ::growbox::ipo::Inventory sensor_boot = [] {
    auto inventory = static_cast<const ::growbox::ipo::Inventory&>(ipo_reference);
    inventory.actuators = {};
    inventory.actuator_count = 0U;
    std::uint8_t count = 0U;
    for (std::size_t i = 0; i < inventory.device_count; ++i) {
      const auto& d = inventory.devices[i];
      if (d.driver != ::growbox::ipo::Driver::Rf433BinarySocket)
        inventory.devices[count++] = d;
    }
    for (std::size_t i = count; i < inventory.devices.size(); ++i)
      inventory.devices[i] = {};
    inventory.device_count = count;
    return inventory;
  }();
  static output::ConfiguredOutputEquipment equipment(sensor_boot, {}, 0U);
#else
  static output::ConfiguredOutputEquipment equipment(
      ipo_reference, runtime::makeMintOutputAdapters(io_owner.rfOutputTransport()), 3U);
#endif
  static runtime::RuntimePersistenceOwner persistence_owner(equipment);
  persistence_owner.initialize(nvs_ready);
  if (!persistence_owner.stateStoreReady()) {
    ESP_LOGE(kTag, "Output state-store shadow configuration failed");
  }
  if (!persistence_owner.valid()) {
    const auto& persistence_init = persistence_owner.initResult();
    ESP_LOGW(kTag, "Output persistence unavailable status=%u store_status=%u; using safe policy",
             static_cast<unsigned>(persistence_init.status),
             static_cast<unsigned>(persistence_init.load.status));
  }

  static runtime::RuntimeExecutionStatus execution_status;
  execution_status.transport_available = runtime_config::kRealOutputsEnabled && rf_ready;
  execution_status.output_ready = false;

  // The pre-supervisor Gate6 qualification path was a direct configured-output writer. Keep the
  // build knob fail-closed until the current supervisor-owned qualification contract is used.
  if (runtime_config::kThermalTestSequenceEnabled) {
    ESP_LOGW(kTag,
             "Legacy Gate6 thermal qualification is retired; locking real transport until A13");
    execution_status.transport_available = false;
  }

  output::AsyncMaintenanceTransport* commissioning_transport = nullptr;
  output::AsyncMaintenanceTransport* normal_async = nullptr;
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC_DEFAULTS
  static runtime::LocalShellyDiagnostic local_shelly(runtime::localShellyDiagnosticTargets());
#else
  static runtime::LocalShellyDiagnostic local_shelly({});
#endif
#if !defined(BLOOMML_LAB_RF_SERVICE) && !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  normal_async = &local_shelly.transport();
#endif
#endif
#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
  static std::optional<runtime::ShellyCommissioningOwner> shelly_owner;
  if (commissioning && nvs_ready && persistence_owner.stateStoreReady() &&
      commissioning->validFor(persistence_owner.policy())) {
    shelly_owner.emplace(commissioning->shelly);
    if (shelly_owner->begin())
      commissioning_transport = shelly_owner->transport();
  }
#endif
  static runtime::RuntimeOutputOwner output_owner(
      equipment, execution_status, rf_diagnostics, persistence_owner.policy(),
      persistence_owner.stateStore(), commissioning_transport, normal_async);
  const bool output_bindings_valid = output_owner.bindingsValid();
  if (!output_bindings_valid || persistence_owner.initResult().status ==
                                    output::OutputPersistenceCoordinatorStatus::InvalidPolicy) {
    execution_status.transport_available = false;
  }
  if (runtime_config::kRealOutputsEnabled && !execution_status.transport_available) {
    ESP_LOGE(kTag, "Real-output transport unavailable; automatic outputs remain fake-locked");
  }

  static runtime::RuntimeTimingMetrics runtime_timing{};
  runtime_timing.loop_active.budget_us = kTickIntervalMs * 1000U;

  // Shared, typed and validated profile owner. Only the built-in Mint profile is active:
  // no external v2 apply/NVS writes are enabled by this integration milestone.
  // The compiled graph supplies the configured equipment; the closed
  // activation gate still prohibits replacing it from NVS or the UI.
  const auto ipo_admission = ::growbox::ipo::assessCrowPanelReference(ipo_reference);
  ESP_LOGI(kTag,
           "ipo_graph board_reference=%d admission=%u can_apply=%d devices=%u inputs=%u outputs=%u "
           "links=%u",
           ipo_admission.matches_compiled_board, static_cast<unsigned>(ipo_admission.status),
           ipo_admission.apply_authorized, static_cast<unsigned>(ipo_reference.device_count),
           static_cast<unsigned>(ipo_reference.signal_count),
           static_cast<unsigned>(ipo_reference.actuator_count),
           static_cast<unsigned>(ipo_reference.link_count));

  // Read-only journal inspection. Even a valid stored v2 profile is NOT
  // activated on boot: the compiled Mint Rule and OutputSupervisor stay authoritative.
  static runtime::profile::IpoProfileNvsJournal ipo_journal;
  static runtime::profile::IpoJournalReadResult ipo_boot_store{};
  if (nvs_ready) {
    ipo_boot_store = ipo_journal.load();
  } else {
    ipo_boot_store.status = runtime::profile::IpoJournalStatus::StorageUnavailable;
  }
  ESP_LOGI(
      kTag, "ipo_nvs boot_read_status=%u stored=%d backup=%d generation=%lu applied=0",
      static_cast<unsigned>(ipo_boot_store.status), ipo_boot_store.stored,
      ipo_boot_store.selected_backup,
      static_cast<unsigned long>(ipo_boot_store.stored ? ipo_boot_store.profile.generation : 0U));

  static runtime::RuntimeScheduleProfileOwner profile_owner;
  static runtime::RuntimeInputRegistry input_registry(ipo_reference, ble, scd41);
#if defined(BLOOMML_LOCAL_HTTP) && !defined(BLOOMML_LAB_RF_SERVICE) &&                             \
    !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  (void)input_registry.rebind(sensor_boot);
#endif
  runtime::RuntimeInsideSource inside(input_registry, profile_owner);
  runtime::RuntimeNearbySource outside(input_registry, profile_owner);
  const bool schedule_profile_valid = profile_owner.valid();
  runtime::ConfiguredScheduleConfigSource schedule_config(profile_owner, equipment.capabilities());
  runtime::ConfiguredClockSource configured_clock(ipo_reference, clock);
#if defined(BLOOMML_LOCAL_HTTP) && !defined(BLOOMML_LAB_RF_SERVICE) &&                             \
    !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  (void)configured_clock.rebind(sensor_boot);
#endif
  CompositeClimateSnapshotProvider composite(inside, outside, configured_clock, schedule_config);
  if (!schedule_profile_valid || !ipo_admission.matches_compiled_board) {
    ESP_LOGE(kTag, "IPO reference or schedule invalid; locking physical outputs");
    execution_status.transport_available = false;
    execution_status.output_ready = false;
  }

  if (!output_owner.valid()) {
    ESP_LOGE(kTag, "Output supervisor/lifecycle composition invalid; physical execution locked");
    execution_status.transport_available = false;
    execution_status.output_ready = false;
  }

#ifdef BLOOMML_LAB_RF_SERVICE
  if (!rf_ready || !nvs_ready || !output_owner.valid() || !output_bindings_valid ||
      !schedule_profile_valid || !ipo_admission.matches_compiled_board ||
      persistence_owner.initResult().status ==
          output::OutputPersistenceCoordinatorStatus::InvalidPolicy) {
    (void)output_owner.lifecycle().apply(output::OutputLifecycleCommand::EnterFault);
  }
  ESP_LOGI(kTag, "rf_service_v=1 maintenance_only=1 automation_transport=0 mode=%u",
           static_cast<unsigned>(output_owner.lifecycle().mode()));
#endif

#ifdef BLOOMML_WIFI_PROVISIONING
  static_assert(!runtime_config::kRealOutputsEnabled,
                "Read-only networking cannot enable automatic physical outputs");
  static runtime::RuntimeWifiProvisioningTask wifi_provisioning;
  const bool wifi_provisioning_ready =
      runtime_config::kServiceConsoleEnabled && wifi_provisioning.begin();
#endif

#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
#if !defined(BLOOMML_LAB_RF_SERVICE) && !defined(BLOOMML_LAB_NATIVE_COMMISSIONING)
  const bool production_neutral_apply = nvs_ready;
#else
  constexpr bool production_neutral_apply = false;
#endif
  static runtime::profile::RuntimeNeutralActivationGate ipo_activation_gate(
      production_neutral_apply, output_owner, equipment, execution_status, input_registry,
      configured_clock, schedule_config, local_shelly, wifi_provisioning);
#else
  static runtime::profile::ClosedIpoActivationGate ipo_activation_gate;
#endif
#ifdef BLOOMML_LOCAL_HTTP
  static EXT_RAM_BSS_ATTR runtime::profile::IpoProfileActivationTransaction ipo_activation(
#else
  static runtime::profile::IpoProfileActivationTransaction ipo_activation(
#endif
      ipo_journal, profile_owner, ipo_boot_store, ipo_activation_gate);
#ifdef BLOOMML_LOCAL_HTTP
  ESP_LOGI(kTag, "MEMORY_PLACEMENT ipo_transaction_psram=%u bytes=%u",
           esp_ptr_external_ram(&ipo_activation) ? 1U : 0U,
           static_cast<unsigned>(sizeof(ipo_activation)));
#endif

  runtime::Stage28ServiceConsole service_console(
      {runtime_config::kServiceConsoleEnabled, runtime_config::kFirmwareGitSha,
       &execution_status.output_ready, &storage_logger, &runtime_timing,
       &output_owner.automationControl(), &output_owner.manualControl(),
       &output_owner.maintenanceControl(), &profile_owner, &ipo_boot_store, &inside, &outside,
       &ipo_activation
#ifdef BLOOMML_WIFI_PROVISIONING
       ,
       wifi_provisioning_ready ? &wifi_provisioning : nullptr
#endif
      },
      ble, scd41, clock, rf_diagnostics);
  const bool service_console_ready = service_console.begin();

  static runtime::RuntimeControlOwner control_owner;
  ClimateApplication application(control_owner.runtimeController(), composite,
                                 output_owner.supervisorSink());
#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
  ipo_activation_gate.bindApplication(application);
  if (production_neutral_apply) {
    ipo_activation_gate.restoreShellyIdentities();
    (void)ipo_activation.armStoredBootRestore(static_cast<std::uint64_t>(esp_timer_get_time()) /
                                              1000U);
    service_console.bindShellyEnrollment(
        [](void* context, const runtime::ShellyReadOnlyTargets& targets,
           std::uint64_t now) noexcept {
          return static_cast<runtime::profile::RuntimeNeutralActivationGate*>(context)
              ->enrollShelly(targets, now);
        },
        &ipo_activation_gate);
  }
  if (production_neutral_apply) {
    ipo_activation_gate.bindRf(runtime::makeMintOutputAdapters(io_owner.rfOutputTransport()), 3U,
                               rf_ready);
    service_console.bindRfOffConfirmation(
        [](void* context, std::uint32_t slot, std::uint64_t now) noexcept {
          return static_cast<runtime::profile::RuntimeNeutralActivationGate*>(context)
              ->confirmRfOff(slot, now);
        },
        &ipo_activation_gate);
  }
#endif

  const auto& boot_identity = runtime::bootIdentity(runtime_config::kFirmwareGitSha);
  const esp_reset_reason_t reset_reason =
      static_cast<esp_reset_reason_t>(boot_identity.reset_reason);
  runtime::configureStage28eLogging(boot_identity);
#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
  if (production_neutral_apply)
    ipo_activation_gate.bindBoot(boot_identity.boot_id);
#endif

  display::DisplayTelemetryObserver* display_observer = nullptr;
  display::CrowPanelDisplayService* display_service = nullptr;
  display::CrowPanelButtonInput* display_buttons = nullptr;
  bool display_ready = false;
  bool display_buttons_ready = false;
  if constexpr (runtime_config::kEinkDisplayEnabled) {
    display::DisplayRuntimeConfig display_config{};
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    display_config.lab_rf_approval_enabled = true;
#endif
    // Main-owner presentation state only. The worker receives frame copies;
    // ISR/queue controls, output authority and storage owners stay internal.
#ifdef BLOOMML_LOCAL_HTTP
    static EXT_RAM_BSS_ATTR display::DisplayTelemetryObserver enabled_display_observer(
#else
    static display::DisplayTelemetryObserver enabled_display_observer(
#endif
        {stage28d::kExhaustFanEndpoint, stage28d::kScheduledLightEndpoint,
         stage28d::kHumidifierEndpoint},
        runtime_config::kFirmwareGitSha, display_config);
    // CPU-only framebuffer; SSD1680 SPI transfers use a separate 64-byte
    // chunk with DMA disabled. Preserve static lifetime and one-buffer ownership.
#ifdef BLOOMML_LOCAL_HTTP
    static EXT_RAM_BSS_ATTR display::DisplayMonochromeRaster::Buffer display_framebuffer{};
#else
    static display::DisplayMonochromeRaster::Buffer display_framebuffer{};
#endif
    static display::CrowPanelSsd1680DisplayBackend display_backend(
        display::CrowPanelSsd1680Config{
            {runtime_config::kEinkSclkGpio, runtime_config::kEinkMosiGpio,
             runtime_config::kEinkCsGpio, runtime_config::kEinkDcGpio, runtime_config::kEinkRstGpio,
             runtime_config::kEinkBusyGpio, runtime_config::kEinkPowerGpio},
            display::Ssd1680Rotation::CounterClockwise90,
        },
        display_framebuffer);
#ifdef BLOOMML_LOCAL_HTTP
    static EXT_RAM_BSS_ATTR display::DisplayServicePresentationState display_presentation{};
#else
    static display::DisplayServicePresentationState display_presentation{};
#endif
    static display::CrowPanelDisplayService enabled_display_service(
        enabled_display_observer, display_backend, display_presentation);
    static display::CrowPanelButtonInput enabled_display_buttons({
        {runtime_config::kEinkKeyHomeGpio, runtime_config::kEinkKeyBackGpio,
         runtime_config::kEinkKeyPreviousGpio, runtime_config::kEinkKeyNextGpio,
         runtime_config::kEinkKeyOkGpio},
    });
#ifdef BLOOMML_LOCAL_HTTP
    const bool framebuffer_in_psram = esp_ptr_external_ram(display_framebuffer.data());
    ESP_LOGI(kTag, "MEMORY_PLACEMENT display_framebuffer_psram=%u bytes=%u",
             framebuffer_in_psram ? 1U : 0U, static_cast<unsigned>(display_framebuffer.size()));
    const bool observer_in_psram = esp_ptr_external_ram(&enabled_display_observer);
    ESP_LOGI(kTag, "MEMORY_PLACEMENT display_observer_psram=%u bytes=%u",
             observer_in_psram ? 1U : 0U, static_cast<unsigned>(sizeof(enabled_display_observer)));
    const bool presentation_in_psram = esp_ptr_external_ram(&display_presentation);
    ESP_LOGI(kTag, "MEMORY_PLACEMENT display_presentation_psram=%u bytes=%u",
             presentation_in_psram ? 1U : 0U, static_cast<unsigned>(sizeof(display_presentation)));
    display_ready = framebuffer_in_psram && observer_in_psram && presentation_in_psram &&
                    enabled_display_service.begin();
#else
    display_ready = enabled_display_service.begin();
#endif
    if (display_ready) {
      display_observer = &enabled_display_observer;
      display_service = &enabled_display_service;
      display_buttons_ready = enabled_display_buttons.begin();
      if (display_buttons_ready) {
        display_buttons = &enabled_display_buttons;
      } else {
        ESP_LOGE(kTag, "E-ink button input failed to start; navigation buttons disabled");
      }
    } else {
      ESP_LOGE(kTag, "E-ink display worker failed to start; display remains disabled");
    }
  }

  runtime::TelemetryReporter telemetry_reporter(
      ble, scd41, clock, storage_logger, storage_logger_ready,
      static_cast<std::int32_t>(reset_reason), display_observer);
#ifdef BLOOMML_LAB_STAGE13
  telemetry_reporter.setShadowDiagnostics(control_owner.shadowDiagnostics());
#endif

  ESP_LOGI(kTag,
           "ipo_schedule_profile generation=%lu valid=%d origin=builtin-mint persisted=0 "
           "applied_from_v2=0",
           static_cast<unsigned long>(profile_owner.generation()), schedule_profile_valid);

  ESP_LOGI(kTag,
           "Stage27 real-input runtime: nvs=%d nvs_recovered=%d i2c=%d scd41=%d ds3231=%d "
           "ble=%d sd=%d flash_fallback=%d storage_logger=%d rf433_loopback=%d "
           "rf433_tx_gpio=%d rf433_rx_gpio=%d service_console=%d eink_requested=%d "
           "eink_ready=%d eink_buttons_ready=%d real_outputs_requested=%d real_outputs_ready=%d "
           "thermal_test=%d "
           "outputs=%s",
           nvs_ready, nvs_owner.erasedOnRecovery(), i2c_ready, scd41_ready, rtc_ready, ble_ready,
           storage_config.sd_enabled, storage_config.flash_fallback_enabled, storage_logger_ready,
           rf_ready, runtime_config::kRf433TxGpio, runtime_config::kRf433RxGpio,
           service_console_ready, runtime_config::kEinkDisplayEnabled, display_ready,
           display_buttons_ready, runtime_config::kRealOutputsEnabled,
           execution_status.output_ready, runtime_config::kThermalTestSequenceEnabled,
           execution_status.output_ready ? "real-bounded" : "fake-locked");
  GROWBOX_STAGE28E_LOG_INFO(runtime::DiagnosticLogModule::Sys,
                            "boot firmware_sha=%s reset_reason=%d started_us=%llu outputs=%s",
                            boot_identity.firmware_sha, static_cast<int>(reset_reason),
                            static_cast<unsigned long long>(boot_identity.started_monotonic_us),
                            execution_status.output_ready ? "real-bounded" : "fake-locked");

  runtime::Tp357LampSafetySource lamp_temperature(ble);
  const auto endpointFor = [&](output::OutputEndpointRole role) noexcept {
    const auto* item = output::findOutputPolicyRole(equipment.policy(), role);
    return equipment.valid() && item ? item->endpoint : output::kInvalidOutputEndpoint;
  };
  // Same boot identity as existing diagnostics. No second hardware sample or network listener.
  static runtime::admin::CycleSnapshotMailbox cycle_observer(boot_identity.boot_id);
#ifdef BLOOMML_LOCAL_HTTP
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
  service_console.bindLocalShellyDiagnostic(local_shelly);
  static runtime::admin::EspLocalHttpPanel local_panel(
      wifi_provisioning, cycle_observer, &local_shelly.meters(), &ble, &storage_logger);
#else
  static runtime::admin::EspLocalHttpPanel local_panel(wifi_provisioning, cycle_observer, nullptr,
                                                       &ble, &storage_logger);
#endif
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  static EXT_RAM_BSS_ATTR runtime::admin::SocketApi local_rf_inventory{};
  static EXT_RAM_BSS_ATTR runtime::admin::SocketHttpResponseBuffer local_rf_response{};
  static runtime::admin::LocalRfSocketService local_rf_service(
      output_owner.maintenanceControl(), local_rf_inventory, local_rf_response);
  const bool local_rf_psram =
      esp_ptr_external_ram(&local_rf_inventory) && esp_ptr_external_ram(local_rf_response.data());
  ESP_LOGI(kTag, "MEMORY_PLACEMENT local_rf_bulk_psram=%d bytes=%u", local_rf_psram,
           static_cast<unsigned>(sizeof(local_rf_inventory) + sizeof(local_rf_response)));
  if (local_rf_psram && local_rf_service.valid() && local_panel.bindRfService(local_rf_service))
    service_console.bindLocalRfPanel(local_panel);
#endif
  service_console.bindOwnerProofPanel(local_panel);
#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
  if (production_neutral_apply)
    (void)local_panel.bindProfileOwner(ipo_activation);
#endif
  if (wifi_provisioning_ready && !local_panel.begin())
    ESP_LOGE(kTag, "Local HTTP panel task unavailable");
#endif
#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
  static std::optional<runtime::admin::EspNativeAdmin> native_admin;
  runtime::admin::EspNativeAdmin* native_admin_ready = nullptr;
  bool clock_confirmed = false;
  if (commissioning_transport && commissioning && wifi_provisioning_ready && output_owner.valid() &&
      output_bindings_valid && schedule_profile_valid && ipo_admission.matches_compiled_board &&
      persistence_owner.initResult().status !=
          output::OutputPersistenceCoordinatorStatus::InvalidPolicy) {
    native_admin.emplace(wifi_provisioning, *commissioning->password, commissioning->entropy,
                         commissioning->identity, commissioning->origin, cycle_observer,
                         output_owner.maintenanceControl(), commissioning->assets,
                         commissioning->asset_count, commissioning->enabled);
    if (native_admin->bindShelly(*shelly_owner) && native_admin->beginServer())
      native_admin_ready = &*native_admin;
  }
#endif
#ifdef BLOOMML_LOCAL_HTTP
  std::uint64_t last_ntp_sync_unix_s = 0U;
#endif
  runtime::RealInputRuntimeServices services{
      {lamp_temperature, configured_clock, profile_owner},
      application,
      {control_owner.lampSafety(), execution_status, output_owner.transport(),
       output_owner.lifecycle(), output_owner.lifecycleExecutor(), output_owner.runtimeLifecycle(),
       output_owner.automationControl(), output_owner.manualControl(),
       output_owner.maintenanceControl(), output_owner.supervisorSink(),
       persistence_owner.persistence(), persistence_owner.stateStore(), output_bindings_valid,
       endpointFor(output::OutputEndpointRole::ScheduledLight),
       endpointFor(output::OutputEndpointRole::ExhaustFan), &equipment},
      {service_console, rf_diagnostics, telemetry_reporter, runtime_timing, &cycle_observer,
       storage_logger_ready ? &storage_logger : nullptr, &ipo_activation,
#ifdef BLOOMML_WIFI_PROVISIONING
       wifi_provisioning_ready ? &wifi_provisioning : nullptr
#else
       nullptr
#endif
#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
       ,
       native_admin_ready, native_admin_ready ? commissioning->endpoint_ready : nullptr
#endif
      },
  };
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  services.support.local_rf_panel = &local_panel;
#endif
#ifdef BLOOMML_LOCAL_HTTP
  services.support.last_ntp_sync_unix_s = &last_ntp_sync_unix_s;
  services.outputs.command_ingress = &local_panel.ownerIngress();
#endif
  services.outputs.normal_async = normal_async;
#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
  if (production_neutral_apply) {
    services.outputs.persistence_suspended = &ipo_activation_gate.persistenceSuspended();
    services.outputs.admission = &ipo_activation_gate.admission();
    services.outputs.admission_owner = &ipo_activation_gate;
    services.outputs.refresh_admission = [](void* context, std::uint64_t now, bool safe) noexcept {
      static_cast<runtime::profile::RuntimeNeutralActivationGate*>(context)->refreshAdmission(
          ipo_activation.readback(), now, safe);
    };
  }
#endif
  runtime::RealInputRuntimeCoordinator coordinator(services);
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
  static_assert(!runtime_config::kRealOutputsEnabled &&
                !runtime_config::kRf433RemoteCaptureEnabled);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  static_assert(runtime_config::kRf433LoopbackEnabled);
#else
  static_assert(!runtime_config::kRf433LoopbackEnabled);
#endif
#endif

#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  std::uint32_t last_button_drops = 0U;
#endif
#ifdef BLOOMML_LOCAL_HTTP
  bool network_rtc_corrected = false;
  std::uint64_t network_rtc_corrected_ms = 0U;
#endif
  while (true) {
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    display::DisplayRfApproval approval{};
    bool approval_selected = false;
    bool approval_interrupted = false;
    std::uint64_t approval_selected_ms = 0U;
    std::uint64_t approval_service = 0U;
#endif
    const std::uint64_t loop_started_us = static_cast<std::uint64_t>(esp_timer_get_time());
    if (display_buttons != nullptr && display_observer != nullptr) {
      display::DisplayButtonEvent event{};
      while (display_buttons->poll(event)) {
        const bool display_changed = display_observer->handleButtonEvent(event);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
        if (approval_selected)
          approval_interrupted = true;
        const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
        display::DisplayRfApproval selected{};
        if (display_observer->takeRfApproval(now, selected)) {
          approval = selected;
          approval_selected = true;
          approval_selected_ms = event.timestamp_ms;
        }
#endif
        if (event.gesture == display::DisplayButtonGesture::Press) {
          ESP_LOGI(kTag, "E-ink button press button=%u display_changed=%d page=%u menu=%d",
                   static_cast<unsigned>(event.button), display_changed,
                   static_cast<unsigned>(display_observer->page()), display_observer->menuActive());
        } else {
          ESP_LOGI(kTag,
                   "E-ink button long_press button=%u display_changed=%d page=%u menu=%d "
                   "timestamp_ms=%llu",
                   static_cast<unsigned>(event.button), display_changed,
                   static_cast<unsigned>(display_observer->page()), display_observer->menuActive(),
                   static_cast<unsigned long long>(event.timestamp_ms));
        }
      }
    }
#ifdef BLOOMML_LOCAL_HTTP
    if (display_observer != nullptr) {
      display::DisplayLocalNetwork network{};
      network.enabled = wifi_provisioning_ready;
      const auto formatIp = [](const runtime::WifiReadiness& ip, auto& text) {
        if (ip.ready)
          std::snprintf(text.data(), text.size(), "%u.%u.%u.%u", ip.ipv4[0], ip.ipv4[1], ip.ipv4[2],
                        ip.ipv4[3]);
      };
      formatIp(wifi_provisioning.apReadiness(), network.ap_ip);
      formatIp(wifi_provisioning.readiness(), network.sta_ip);
      wifi_provisioning.readSetupDisplay(network.setup_ssid, network.setup_password);
      display_observer->setLocalNetwork(network);
    }
#endif
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    if (display_buttons != nullptr) {
      const auto drops = display_buttons->status().queue_drops;
      approval_interrupted = approval_interrupted || drops != last_button_drops;
      last_button_drops = drops;
    }
    const auto approval_endpoint = static_cast<output::OutputEndpointId>(approval.socket);
    const auto approval_state =
        approval.on ? output::BinaryOutputState::On : output::BinaryOutputState::Off;
    if (approval_selected && !approval_interrupted && display_service != nullptr)
      approval_service = local_panel.preparePhysicalRfApproval(output_owner.maintenanceControl(),
                                                               approval_endpoint, approval_state,
                                                               rf_diagnostics.ready());
#endif
#ifdef BLOOMML_LOCAL_HTTP
    // CMake already rejects real-output and commissioning builds for this
    // profile. Do not extend unauthenticated SNTP to an admitted output profile.
    static_assert(!runtime_config::kRealOutputsEnabled &&
                  !runtime_config::kThermalTestSequenceEnabled &&
                  !runtime_config::kRf433RemoteCaptureEnabled);
    const auto rtc_now_ms = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
    std::uint64_t network_utc_s{};
    if (!execution_status.transport_available && !ipo_activation.readback().active_is_neutral_ram &&
        wifi_provisioning_ready && clock.available() && clock.successfulReadCount() != 0U &&
        rtc_now_ms >= clock.lastSuccessfulReadMs() &&
        rtc_now_ms - clock.lastSuccessfulReadMs() <= runtime::kNetworkClockRtcMaxAgeMs &&
        wifi_provisioning.takeNetworkClock(rtc_now_ms, network_utc_s)) {
      const auto action = runtime::networkClockCorrection(
          network_utc_s, rtc_now_ms, clock.available(), clock.trusted(),
          clock.successfulReadCount(), clock.lastSuccessfulReadMs(), clock.lastTrustedUnixTimeS(),
          network_rtc_corrected, network_rtc_corrected_ms);
      using Correction = runtime::NetworkClockCorrection;
      if (action == Correction::Recover || action == Correction::Correct) {
        const auto started = static_cast<std::uint64_t>(esp_timer_get_time());
        const bool ok = clock.synchronizeUnixTimeUtc(network_utc_s, rtc_now_ms);
        if (ok) {
          network_rtc_corrected = true;
          network_rtc_corrected_ms = rtc_now_ms;
          last_ntp_sync_unix_s = network_utc_s;
        }
        ESP_LOGI("LocalNtp",
                 "RTC_SYNC source=ntp ok=%d utc_s=%llu elapsed_us=%llu locked_profile=1", ok,
                 static_cast<unsigned long long>(network_utc_s),
                 static_cast<unsigned long long>(esp_timer_get_time() - started));
      } else {
        ESP_LOGI("LocalNtp", "RTC_SYNC skipped reason=%u locked_profile=1",
                 static_cast<unsigned>(action));
      }
      wifi_provisioning.completeNetworkClock();
    }
#endif
#ifdef BLOOMML_LOCAL_HTTP
#if defined(BLOOMML_LOCAL_SHELLY_DIAGNOSTIC) && defined(BLOOMML_WIFI_PROVISIONING)
    if (!production_neutral_apply)
#endif
      local_panel.serviceProfileOwner();
#endif
    coordinator.tick(loop_started_us);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    if (approval_selected) {
      const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
      const bool accepted =
          approval_service && now >= approval_selected_ms && now - approval_selected_ms <= 2000U &&
          display_buttons->status().queue_drops == last_button_drops &&
          local_panel.completePhysicalRfApproval(approval_service, approval_endpoint,
                                                 approval_state, rf_diagnostics.ready());
      ESP_LOGI(kTag, "Physical RF approval socket=%u state=%s armed=%d",
               static_cast<unsigned>(approval.socket), approval.on ? "on" : "off", accepted);
    }
#endif
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
    bool allow_shelly_probe = true;
#if defined(BLOOMML_LOCAL_HTTP) && defined(BLOOMML_WIFI_PROVISIONING)
    // Locked/disabled work may drain; in Automatic only authenticated Pause reserves a window.
    // The coordinator above still evaluates Safety and services its owner.
    const bool profile_drain_window =
        production_neutral_apply &&
        (!execution_status.transport_available ||
         output_owner.lifecycle().mode() == output::SupervisorMode::Disabled);
    allow_shelly_probe =
        !(production_neutral_apply &&
          (profile_drain_window
               ? local_panel.profileWorkPending()
               : (output_owner.lifecycle().mode() == output::SupervisorMode::Automatic &&
                  local_panel.profilePausePending())));
#endif
    if (wifi_provisioning_ready)
      local_shelly.tick(loop_started_us / 1000U, wifi_provisioning.readiness(), allow_shelly_probe);
#if defined(BLOOMML_WIFI_PROVISIONING)
#ifdef BLOOMML_LOCAL_HTTP
    // Complete existing observation first; do not start a second one over a
    // queued profile request. Never bypass the transaction's fresh OFF,
    // station, lifecycle, identity or safety checks.
    if (production_neutral_apply)
      local_panel.serviceProfileOwner(local_shelly.drained(), !profile_drain_window);
#endif
    if (production_neutral_apply)
      (void)ipo_activation.serviceStoredBootRestore(
          static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U);
#endif
#endif
#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
    if (native_admin_ready && !clock_confirmed) {
      runtime::admin::CycleSnapshot sample{};
      const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
      std::uint64_t reference{};
      if (cycle_observer.read(now, 3000U, sample) == runtime::admin::SnapshotReadStatus::Fresh &&
          commissioning->clock_reference(sample, reference))
        clock_confirmed = native_admin_ready->confirmClock(sample, now, reference);
    }
#endif
    if (display_service != nullptr) {
      display_service->tick(loop_started_us / 1000U);
    }
    vTaskDelay(pdMS_TO_TICKS(kTickIntervalMs));
  }
}

} // namespace growbox::app::climate_io
