#pragma once

#include "climate/runtime/console/ServiceConsoleTextSink.h"
#include "climate/runtime/console/Stage28ServiceConsoleOutputCommands.h"
#include "climate/runtime/console/Stage28ServiceConsoleStorageCommands.h"
#include "climate/runtime/console/Stage28ServiceConsoleSystemCommands.h"
#include "climate/runtime/diagnostics/Stage28eDiagnosticsCore.h"

#ifdef BLOOMML_WIFI_PROVISIONING
#include "climate/runtime/network/RuntimeWifiPrivateIngress.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#endif

#include <array>
#include <cstddef>
#include <cstdint>

namespace growbox::app::climate_io::storage {
class Stage27TelemetryLogger;
}
namespace growbox::app::output {
class OutputAutomationControl;
class OutputManualControl;
class OutputMaintenanceControl;
} // namespace growbox::app::output
namespace growbox::app::climate_io::native {
class BleClimateScanner;
class Scd41InsideSource;
class Ds3231ClockSource;
} // namespace growbox::app::climate_io::native
namespace growbox::app::climate_io::runtime {
class RfDiagnostics;
class LocalShellyDiagnostic;
struct ShellyReadOnlyTargets;
namespace admin {
class EspLocalHttpPanel;
}
class RuntimeScheduleProfileOwner;
class RuntimeInsideSource;
class RuntimeNearbySource;
namespace profile {
struct IpoJournalReadResult;
class IpoProfileActivationTransaction;
} // namespace profile

class Stage28ServiceConsole final : public ServiceConsoleTextSink {
public:
  struct Config {
    bool enabled{true};
    const char* firmware_sha{"unknown"};
    const bool* real_outputs_active{nullptr};
    const storage::Stage27TelemetryLogger* storage_logger{nullptr};
    const RuntimeTimingMetrics* timing_metrics{nullptr};
    ::growbox::app::output::OutputAutomationControl* automation_control{nullptr};
    ::growbox::app::output::OutputManualControl* manual_control{nullptr};
    ::growbox::app::output::OutputMaintenanceControl* maintenance_control{nullptr};
    const RuntimeScheduleProfileOwner* schedule_profile{nullptr};
    const profile::IpoJournalReadResult* profile_store{nullptr};
    const RuntimeInsideSource* inside_source{nullptr};
    const RuntimeNearbySource* nearby_source{nullptr};
    const profile::IpoProfileActivationTransaction* profile_activation{nullptr};
#ifdef BLOOMML_WIFI_PROVISIONING
    RuntimeWifiProvisioningTask* wifi_provisioning{nullptr};
#endif
  };

  Stage28ServiceConsole(Config config, native::BleClimateScanner& ble,
                        native::Scd41InsideSource& scd41, native::Ds3231ClockSource& clock,
                        RfDiagnostics& rf_diagnostics) noexcept;
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  void bindLocalRfPanel(admin::EspLocalHttpPanel& panel) noexcept {
    local_rf_panel_ = &panel;
  }
#endif
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
  void bindLocalShellyDiagnostic(LocalShellyDiagnostic& diagnostic) noexcept {
    local_shelly_ = &diagnostic;
  }
#endif
#ifdef BLOOMML_LOCAL_HTTP
  void bindOwnerProofPanel(admin::EspLocalHttpPanel& panel) noexcept {
    owner_proof_panel_ = &panel;
  }
#endif
  using RfOffConfirmation = bool (*)(void*, std::uint32_t, std::uint64_t) noexcept;
  void bindRfOffConfirmation(RfOffConfirmation confirm, void* context) noexcept {
    rf_off_confirmation_ = confirm;
    rf_confirmation_context_ = context;
  }
  using ShellyEnrollment = bool (*)(void*, const ShellyReadOnlyTargets&, std::uint64_t) noexcept;
  void bindShellyEnrollment(ShellyEnrollment enroll, void* context) noexcept {
    shelly_enrollment_ = enroll;
    shelly_enrollment_context_ = context;
  }
  bool begin() noexcept;
  void poll(std::uint64_t now_ms) noexcept;
  bool ready() const noexcept {
    return ready_;
  }

private:
  static constexpr std::size_t kMaximumLineBytes = 160U;
  void processLine(std::uint64_t now_ms) noexcept;
  void printHelp() noexcept;
  void writeText(const char* text) noexcept override;
  void printPrompt() noexcept;
  bool realOutputsActive() const noexcept;
  const char* outputModeName() const noexcept;

  RfOffConfirmation rf_off_confirmation_{};
  void* rf_confirmation_context_{};
  ShellyEnrollment shelly_enrollment_{};
  void* shelly_enrollment_context_{};
  bool enabled_{true};
  const bool* real_outputs_active_{nullptr};
  Stage28ServiceConsoleOutputCommands output_commands_;
  Stage28ServiceConsoleStorageCommands storage_commands_;
  Stage28ServiceConsoleSystemCommands system_commands_;
  std::array<char, kMaximumLineBytes + 1U> line_{};
  std::size_t length_{0U};
  bool discarding_{false};
  bool ready_{false};
#ifdef BLOOMML_LOCAL_HTTP
  admin::EspLocalHttpPanel* owner_proof_panel_{};
#endif
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
  LocalShellyDiagnostic* local_shelly_{};
#endif
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  admin::EspLocalHttpPanel* local_rf_panel_{};
#endif
#ifdef BLOOMML_WIFI_PROVISIONING
  RuntimeWifiProvisioningTask* wifi_provisioning_{};
  RuntimeWifiPrivateIngress wifi_ingress_{};
#endif
};

} // namespace growbox::app::climate_io::runtime
