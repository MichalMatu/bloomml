#pragma once

#include "climate/output/OutputTypes.h"
#include "climate/runtime/core/RuntimeCycleState.h"

#include <cstdint>

namespace growbox::app::output {
class ConfiguredOutputEquipment;
class AsyncMaintenanceTransport;
class OutputAutomationControl;
class OutputLifecycleExecutor;
class OutputMaintenanceControl;
class OutputManualControl;
class OutputPersistenceCoordinator;
class OutputRuntimeLifecycleControl;
class OutputStateStore;
class OutputSupervisorLifecycle;
} // namespace growbox::app::output

namespace growbox::app::climate_io {
class ClimateApplication;
class ClimateOutputSupervisorSink;

class LampSafetyTemperatureSource;
class ClimateClockSource;

namespace stage28d {
class LampSafetyController;
} // namespace stage28d

namespace storage {
class Stage27TelemetryLogger;
}

namespace runtime {
class RfDiagnostics;
class RuntimeWifiProvisioningTask;
namespace profile {
class IpoProfileActivationTransaction;
}
class RuntimeScheduleProfileOwner;
class RuntimeOutputTransport;
class Stage28ServiceConsole;
class TelemetryReporter;
struct RuntimeExecutionStatus;
struct RuntimeOutputAdmission;
struct RuntimeOwnerCommandIngress;
struct RuntimeTimingMetrics;
namespace admin {
class CycleSnapshotMailbox;
class EspNativeAdmin;
class EspLocalHttpPanel;
enum class SocketTransport : std::uint8_t;
} // namespace admin

struct RealInputRuntimeInputServices final {
  LampSafetyTemperatureSource& lamp_temperature;
  ClimateClockSource& clock;
  const RuntimeScheduleProfileOwner& profile;
};

struct RealInputRuntimeOutputServices final {
  stage28d::LampSafetyController& lamp_safety;
  RuntimeExecutionStatus& execution_status;
  RuntimeOutputTransport& transport;
  output::OutputSupervisorLifecycle& lifecycle;
  output::OutputLifecycleExecutor& lifecycle_executor;
  output::OutputRuntimeLifecycleControl& runtime_lifecycle;
  output::OutputAutomationControl& automation_control;
  output::OutputManualControl& manual_control;
  output::OutputMaintenanceControl& maintenance_control;
  ClimateOutputSupervisorSink& supervisor_sink;
  output::OutputPersistenceCoordinator& persistence;
  output::OutputStateStore& state_store;
  bool bindings_valid{false};
  output::OutputEndpointId lamp_endpoint{output::kInvalidOutputEndpoint};
  output::OutputEndpointId exhaust_endpoint{output::kInvalidOutputEndpoint};
  const output::ConfiguredOutputEquipment* equipment{nullptr};
  output::AsyncMaintenanceTransport* normal_async{nullptr};
  const RuntimeOutputAdmission* admission{nullptr};
  const RuntimeOwnerCommandIngress* command_ingress{nullptr};
  const bool* persistence_suspended{nullptr};
  void (*refresh_admission)(void*, std::uint64_t, bool) noexcept = nullptr;
  void* admission_owner{nullptr};
};

struct RealInputRuntimeSupportServices final {
  Stage28ServiceConsole& service_console;
  RfDiagnostics& rf_diagnostics;
  TelemetryReporter& telemetry_reporter;
  RuntimeTimingMetrics& timing;
  admin::CycleSnapshotMailbox* cycle_observer{nullptr};
  const storage::Stage27TelemetryLogger* storage_logger{nullptr};
  const profile::IpoProfileActivationTransaction* profile_readback{nullptr};
  const RuntimeWifiProvisioningTask* wifi{nullptr};
  admin::EspNativeAdmin* native_admin{nullptr};
  bool (*socket_ready)(output::OutputEndpointId, admin::SocketTransport) noexcept = nullptr;
  admin::EspLocalHttpPanel* local_rf_panel{nullptr};
  // Main runtime owner only; nullptr outside the local HTTP profile.
  const std::uint64_t* last_ntp_sync_unix_s{nullptr};
};

struct RealInputRuntimeServices final {
  RealInputRuntimeInputServices inputs;
  ClimateApplication& application;
  RealInputRuntimeOutputServices outputs;
  RealInputRuntimeSupportServices support;
};

class RealInputRuntimeCoordinator final {
public:
  explicit RealInputRuntimeCoordinator(RealInputRuntimeServices services) noexcept
      : services_(services) {}

  void tick(std::uint64_t loop_started_us) noexcept;

private:
  RealInputRuntimeServices services_;
  RuntimeCycleState cycle_state_{};
  RuntimePersistenceRetryState persistence_retry_state_{};
};

} // namespace runtime
} // namespace growbox::app::climate_io
