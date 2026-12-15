#pragma once

#include "climate/ClimateRuntimeController.h"
#include "climate/application/ClimateSemanticOutput.h"
#include "climate/output/ConfiguredOutputPolicies.h"
#include "climate/output/LampSafety.h"
#include "climate/output/OutputStateStore.h"
#include "climate/output/control/OutputAutomationControl.h"
#include "climate/output/control/OutputMaintenanceControl.h"
#include "climate/output/control/OutputManualControl.h"
#include "climate/output/lifecycle/OutputLifecycleExecutor.h"
#include "climate/output/lifecycle/OutputRuntimeLifecycleControl.h"
#include "climate/output/lifecycle/OutputSupervisorLifecycle.h"
#include "climate/output/persistence/OutputNvsBackend.h"
#include "climate/output/persistence/OutputPersistenceCoordinator.h"
#include "climate/output/persistence/OutputPersistenceStore.h"
#include "climate/output/policy/BinaryActuatorPolicy.h"
#include "climate/output/supervisor/ClimateOutputSupervisorSink.h"
#include "climate/output/supervisor/OutputSupervisorExecutor.h"
#include "climate/output/supervisor/OutputSupervisorResolver.h"
#include "climate/rf433/Rf433OutputTransport.h"
#include "climate/rf433/Rf433RmtFrameSender.h"
#include "climate/rf433/Rf433RmtLoopback.h"
#include "climate/runtime/MaintenanceRfTransport.h"
#include "climate/runtime/RuntimeAdapters.h"
#include "climate/runtime/core/RuntimeOutputTransport.h"
#include "climate/runtime/diagnostics/RfDiagnostics.h"
#include "climate/storage/Stage27TelemetryLogger.h"

#ifdef BLOOMML_LAB_STAGE13
#include "climate/runtime/diagnostics/Stage13ShadowProvider.h"
#endif

#include <cstdint>

namespace growbox::app::climate_io::runtime {

class RuntimeNvsOwner final {
public:
  RuntimeNvsOwner() = default;

  RuntimeNvsOwner(const RuntimeNvsOwner&) = delete;
  RuntimeNvsOwner& operator=(const RuntimeNvsOwner&) = delete;

  bool begin() noexcept;

  bool ready() const noexcept {
    return ready_;
  }

  bool erasedOnRecovery() const noexcept {
    return erased_on_recovery_;
  }

  std::int32_t lastError() const noexcept {
    return last_error_;
  }

private:
  bool initialized_{false};
  bool ready_{false};
  bool erased_on_recovery_{false};
  std::int32_t last_error_{0};
};

class RuntimeIoOwner final {
public:
  RuntimeIoOwner() noexcept;

  RuntimeIoOwner(const RuntimeIoOwner&) = delete;
  RuntimeIoOwner& operator=(const RuntimeIoOwner&) = delete;

  const storage::Stage27TelemetryLogger::Config& storageConfig() const noexcept {
    return storage_config_;
  }

  storage::Stage27TelemetryLogger& storageLogger() noexcept {
    return storage_logger_;
  }

  bool beginRf(bool production = false) noexcept;

  RfDiagnostics& rfDiagnostics() noexcept {
    return rf_diagnostics_;
  }

  rf433::Rf433OutputTransport& rfOutputTransport() noexcept {
    return rf_output_transport_;
  }

private:
  storage::Stage27TelemetryLogger::Config storage_config_{};
  storage::Stage27TelemetryLogger storage_logger_;
  RfDiagnosticsConfig rf_diagnostics_config_{};
  rf433::Rf433RmtLoopback rf_radio_;
  RfDiagnostics rf_diagnostics_;
  rf433::Rf433RmtFrameSender rf_frame_sender_;
  rf433::Rf433OutputTransport rf_output_transport_;
};

output::ConfiguredOutputEquipment::Bindings
makeBoardRfOutputAdapters(output::OutputTransport& transport) noexcept;

class RuntimePersistenceOwner final {
public:
  explicit RuntimePersistenceOwner(const output::ConfiguredOutputEquipment& equipment) noexcept;

  RuntimePersistenceOwner(const RuntimePersistenceOwner&) = delete;
  RuntimePersistenceOwner& operator=(const RuntimePersistenceOwner&) = delete;

  void initialize(bool persistent_storage_ready) noexcept;

  bool stateStoreReady() const noexcept {
    return state_store_ready_;
  }

  const output::OutputPersistenceCoordinatorInitResult& initResult() const noexcept {
    return init_result_;
  }

  bool valid() const noexcept {
    return persistence_.valid();
  }

  const output::OutputPolicyConfig& policy() const noexcept;

  output::OutputStateStore& stateStore() noexcept {
    return state_store_;
  }

  output::OutputPersistenceCoordinator& persistence() noexcept {
    return persistence_;
  }

private:
  const output::ConfiguredOutputEquipment& equipment_;
  output::OutputStateStore state_store_{};
  output::OutputNvsBackend nvs_backend_{};
  output::OutputPersistenceStore persistence_store_;
  output::OutputPersistenceCoordinator persistence_;
  output::OutputPersistenceCoordinatorInitResult init_result_{};
  bool state_store_ready_{false};
};

class RuntimeOutputOwner final {
public:
  RuntimeOutputOwner(output::ConfiguredOutputEquipment& equipment,
                     RuntimeExecutionStatus& execution_status, RfDiagnostics& diagnostics,
                     const output::OutputPolicyConfig& policy,
                     output::OutputStateStore& state_store,
                     output::AsyncMaintenanceTransport* async_transport = nullptr,
                     output::AsyncMaintenanceTransport* normal_async = nullptr) noexcept;

  RuntimeOutputOwner(const RuntimeOutputOwner&) = delete;
  RuntimeOutputOwner& operator=(const RuntimeOutputOwner&) = delete;

  bool valid() const noexcept {
    return valid_;
  }

  // A serialized activation transaction must first independently establish
  // safe transition of old outputs, revoke admission and drain the worker.
  // RF transmission is not physical isolation; Shelly requires relay readback.
  bool canReconfigure(bool require_transport_off = true) const noexcept;
  bool replaceQuiesced(const output::ConfiguredOutputEquipment& candidate) noexcept;
  bool bindingsValid() const noexcept {
    return bindings_valid_;
  }

  const output::OutputStateStore& stateStore() const noexcept {
    return state_store_;
  }

  RuntimeOutputTransport& transport() noexcept {
    return supervisor_transport_;
  }

  output::OutputSupervisorLifecycle& lifecycle() noexcept {
    return output_lifecycle_;
  }

  output::OutputLifecycleExecutor& lifecycleExecutor() noexcept {
    return lifecycle_executor_;
  }

  output::OutputRuntimeLifecycleControl& runtimeLifecycle() noexcept {
    return runtime_lifecycle_;
  }

  output::OutputAutomationControl& automationControl() noexcept {
    return automation_control_;
  }

  output::OutputManualControl& manualControl() noexcept {
    return manual_control_;
  }

  output::OutputMaintenanceControl& maintenanceControl() noexcept {
    return maintenance_control_;
  }

  ClimateOutputSupervisorSink& supervisorSink() noexcept {
    return supervisor_sink_;
  }

private:
  output::ConfiguredOutputEquipment& equipment_;
  RuntimeExecutionStatus& execution_status_;
  output::OutputStateStore& state_store_;
  output::OutputPolicyConfig policy_{};
  ClimateSemanticOutputConfig semantic_output_config_{};
  output::ConfiguredOutputPolicies binary_policies_;
  output::ConfiguredOutputTransport configured_transport_;
  output::OutputSupervisorResolverConfig supervisor_config_{};
  RuntimeOutputTransport supervisor_transport_;
  output::OutputSupervisorLifecycle output_lifecycle_;
  output::OutputLifecycleExecutor lifecycle_executor_;
  output::OutputRuntimeLifecycleControl runtime_lifecycle_;
  output::OutputAutomationControl automation_control_;
  output::OutputManualControl manual_control_;
  MaintenanceRfTransport maintenance_rf_transport_;
  output::OutputMaintenanceControl maintenance_control_;
  output::OutputSupervisorResolver supervisor_resolver_;
  output::OutputSupervisorExecutor supervisor_executor_;
  ClimateOutputSupervisorSink supervisor_sink_;
  bool bindings_valid_{false};
  bool valid_{false};
};

class RuntimeControlOwner final {
public:
  RuntimeControlOwner() noexcept;

  RuntimeControlOwner(const RuntimeControlOwner&) = delete;
  RuntimeControlOwner& operator=(const RuntimeControlOwner&) = delete;

  ::growbox::climate::ClimateRuntimeController& runtimeController() noexcept {
    return runtime_controller_;
  }

  stage28d::LampSafetyController& lampSafety() noexcept {
    return lamp_safety_;
  }

#ifdef BLOOMML_LAB_STAGE13
  const Stage13ShadowProvider& shadowDiagnostics() const noexcept {
    return shadow_provider_;
  }
#endif

private:
#ifdef BLOOMML_LAB_STAGE13
  Stage13ShadowProvider shadow_provider_{};
#endif
  ::growbox::climate::ClimateRuntimeController runtime_controller_;
  stage28d::LampSafetyController lamp_safety_;
};

} // namespace growbox::app::climate_io::runtime
