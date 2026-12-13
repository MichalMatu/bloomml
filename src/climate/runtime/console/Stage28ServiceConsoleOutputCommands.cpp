#include "climate/runtime/console/Stage28ServiceConsoleOutputCommands.h"

#include "climate/output/control/OutputAutomationControl.h"
#include "climate/output/control/OutputMaintenanceControl.h"
#include "climate/output/control/OutputManualControl.h"

namespace growbox::app::climate_io::runtime {
namespace {

::growbox::app::output::OutputEndpointRole socketRole(ServiceConsoleRfDevice device) noexcept {
  ::growbox::app::output::OutputEndpointRole role =
      ::growbox::app::output::OutputEndpointRole::ScheduledLight;
  switch (device) {
  case ServiceConsoleRfDevice::Lamp:
    role = ::growbox::app::output::OutputEndpointRole::ScheduledLight;
    break;
  case ServiceConsoleRfDevice::Fan:
    role = ::growbox::app::output::OutputEndpointRole::ExhaustFan;
    break;
  case ServiceConsoleRfDevice::Humidifier:
    role = ::growbox::app::output::OutputEndpointRole::Humidifier;
    break;
  }
  return role;
}

const char* supervisorModeName(::growbox::app::output::SupervisorMode mode) noexcept {
  using ::growbox::app::output::SupervisorMode;
  switch (mode) {
  case SupervisorMode::BootLocked:
    return "boot-locked";
  case SupervisorMode::Arming:
    return "arming";
  case SupervisorMode::Automatic:
    return "automatic";
  case SupervisorMode::Recovering:
    return "recovering";
  case SupervisorMode::Disabled:
    return "disabled";
  case SupervisorMode::FaultLocked:
    return "fault-locked";
  case SupervisorMode::MaintenanceLocked:
    return "maintenance-locked";
  }
  return "unknown";
}

} // namespace

bool Stage28ServiceConsoleOutputCommands::realOutputsActive() const noexcept {
  return config_.real_outputs_active != nullptr && *config_.real_outputs_active;
}

const char* Stage28ServiceConsoleOutputCommands::outputModeName() const noexcept {
  return realOutputsActive() ? "real-bounded" : "fake-locked";
}

bool Stage28ServiceConsoleOutputCommands::handle(const ServiceConsoleCommand& command,
                                                 std::uint64_t now_ms) noexcept {
  switch (command.kind) {
  case ServiceConsoleCommandKind::ManualOutput:
    handleManualOutput(command, now_ms);
    return true;
  case ServiceConsoleCommandKind::ManualHold:
  case ServiceConsoleCommandKind::ManualAuto:
  case ServiceConsoleCommandKind::ManualStatus:
    handleHeldMode(command, now_ms);
    return true;
  case ServiceConsoleCommandKind::AutomationStatus:
    printAutomationStatus();
    return true;
  case ServiceConsoleCommandKind::AutomationEnable:
    handleAutomationRequest(true);
    return true;
  case ServiceConsoleCommandKind::AutomationDisable:
    handleAutomationRequest(false);
    return true;
  case ServiceConsoleCommandKind::MaintenanceStatus:
    printMaintenanceStatus();
    return true;
  case ServiceConsoleCommandKind::MaintenanceEnter:
    handleMaintenanceRequest(true);
    return true;
  case ServiceConsoleCommandKind::MaintenanceExit:
    handleMaintenanceRequest(false);
    return true;
  case ServiceConsoleCommandKind::MaintenanceIdentify:
    handleIdentify(command, now_ms);
    return true;
  case ServiceConsoleCommandKind::MaintenanceRawOutput:
    handleMaintenanceRaw(command, now_ms);
    return true;
  default:
    return false;
  }
}

void Stage28ServiceConsoleOutputCommands::printStatusDetails() noexcept {
  if (config_.automation_control != nullptr) {
    printAutomationStatus();
  }
  if (config_.maintenance_control != nullptr) {
    printMaintenanceStatus();
  }
}

void Stage28ServiceConsoleOutputCommands::printAutomationStatus() noexcept {
  if (config_.automation_control == nullptr) {
    sink_.writeText("automation unavailable\r\n");
    return;
  }
  const auto& control = *config_.automation_control;
  sink_.writeFormatted(
      "automation mode=%s requested=%s transition_active=%d request_pending=%d\r\n",
      supervisorModeName(control.mode()), control.requestedEnabled() ? "on" : "off",
      control.transitionActive(), control.requestPending());
}

void Stage28ServiceConsoleOutputCommands::handleAutomationRequest(bool enabled) noexcept {
  if (config_.automation_control == nullptr) {
    sink_.writeText("error: automation control unavailable\r\n");
    return;
  }
  const bool accepted = config_.automation_control->requestEnabled(enabled);
  sink_.writeFormatted("automation request=%s accepted=%d mode=%s\r\n", enabled ? "on" : "off",
                       accepted, supervisorModeName(config_.automation_control->mode()));
}

void Stage28ServiceConsoleOutputCommands::printMaintenanceStatus() noexcept {
  if (config_.maintenance_control == nullptr) {
    sink_.writeText("maintenance unavailable\r\n");
    return;
  }
  const auto report = config_.maintenance_control->report();
  sink_.writeFormatted(
      "maintenance mode=%s status=%u enter_pending=%d exit_pending=%d rearm_pending=%d "
      "raw_pending=%d raw_result=%d raw_endpoint=%u raw_state=%u tx_status=%u tx_error=%u "
      "physical_state=unknown\r\n",
      supervisorModeName(report.mode), static_cast<unsigned>(report.status), report.enter_pending,
      report.exit_pending, report.rearm_pending, report.raw_pending, report.has_raw_result,
      static_cast<unsigned>(report.raw_command.endpoint),
      static_cast<unsigned>(report.raw_command.state),
      static_cast<unsigned>(report.raw_transport.status),
      static_cast<unsigned>(report.raw_transport.error));
  sink_.writeFormatted("socket_identify active=%d endpoint=%u completed=%u total=8 "
                       "physical_state=unknown\r\n",
                       report.identify_active, static_cast<unsigned>(report.identify_endpoint),
                       report.identify_completed);
}

void Stage28ServiceConsoleOutputCommands::handleMaintenanceRequest(bool enter) noexcept {
  if (config_.maintenance_control == nullptr) {
    sink_.writeText("error: maintenance control unavailable\r\n");
    return;
  }
  const bool accepted = enter ? config_.maintenance_control->requestEnter()
                              : config_.maintenance_control->requestExit();
  sink_.writeFormatted("maintenance request=%s accepted=%d mode=%s\r\n", enter ? "enter" : "exit",
                       accepted, supervisorModeName(config_.maintenance_control->mode()));
}

void Stage28ServiceConsoleOutputCommands::handleIdentify(const ServiceConsoleCommand& command,
                                                         std::uint64_t now_ms) noexcept {
  const bool accepted =
      config_.maintenance_control != nullptr &&
      config_.maintenance_control->requestIdentify(socketRole(command.device), now_ms);
  sink_.writeFormatted("socket_identify_request device=%s accepted=%d queued_only=1\r\n",
                       serviceConsoleRfDeviceName(command.device), accepted);
}

void Stage28ServiceConsoleOutputCommands::handleMaintenanceRaw(const ServiceConsoleCommand& command,
                                                               std::uint64_t now_ms) noexcept {
  if (config_.maintenance_control == nullptr) {
    sink_.writeText("error: maintenance control unavailable\r\n");
    return;
  }
  const auto role = socketRole(command.device);
  const auto state = command.state == ServiceConsoleRfState::On
                         ? ::growbox::app::output::BinaryOutputState::On
                         : ::growbox::app::output::BinaryOutputState::Off;
  const bool accepted = config_.maintenance_control->requestRaw(role, state, now_ms);
  sink_.writeFormatted("maintenance_raw device=%s state=%s accepted=%d mode=%s queued_only=1 "
                       "physical_state=unknown\r\n",
                       serviceConsoleRfDeviceName(command.device),
                       serviceConsoleRfStateName(command.state), accepted,
                       supervisorModeName(config_.maintenance_control->mode()));
}

void Stage28ServiceConsoleOutputCommands::handleHeldMode(const ServiceConsoleCommand& command,
                                                         std::uint64_t now_ms) noexcept {
  using namespace ::growbox::app::output;
  auto* control = config_.manual_control;
  const auto role = socketRole(command.device);
  if (!control) {
    sink_.writeText("manual_mode unavailable\r\n");
    return;
  }
  bool accepted = false;
  // Existing serialized physical UART owner only. Never grant physical
  // admission or change lifecycle here.
  if (command.kind == ServiceConsoleCommandKind::ManualStatus) {
    accepted = control->ownerMode(role).valid;
  } else if (realOutputsActive()) {
    if (command.kind == ServiceConsoleCommandKind::ManualAuto)
      accepted = control->returnToAuto(role);
    else if (command.kind == ServiceConsoleCommandKind::ManualHold) {
      const auto state = command.state == ServiceConsoleRfState::On ? BinaryOutputState::On
                                                                    : BinaryOutputState::Off;
      accepted =
          control->requestHeld(role, state, now_ms).status == OutputManualRequestStatus::Accepted;
    }
  }
  const auto mode = control->ownerMode(role);
  sink_.writeFormatted(
      "manual_mode device=%s accepted=%d valid=%d mode=%s intent=%s "
      "revision=%llu lifecycle=%llu outputs=%s physical_state=unconfirmed\r\n",
      serviceConsoleRfDeviceName(command.device), accepted, mode.valid,
      mode.valid ? (mode.manual ? "manual" : "auto") : "locked",
      mode.valid && mode.manual ? (mode.requested == BinaryOutputState::On ? "on" : "off") : "none",
      static_cast<unsigned long long>(mode.revision),
      static_cast<unsigned long long>(mode.lifecycle_generation), outputModeName());
}

void Stage28ServiceConsoleOutputCommands::handleManualOutput(const ServiceConsoleCommand& command,
                                                             std::uint64_t now_ms) noexcept {
  if (config_.manual_control == nullptr) {
    sink_.writeText("error: manual output control unavailable\r\n");
    return;
  }

  const auto role = socketRole(command.device);

  const auto state = command.state == ServiceConsoleRfState::On
                         ? ::growbox::app::output::BinaryOutputState::On
                         : ::growbox::app::output::BinaryOutputState::Off;
  const auto report = config_.manual_control->request(role, state, now_ms);
  const char* status = "invalid-configuration";
  using ::growbox::app::output::OutputManualRequestStatus;
  switch (report.status) {
  case OutputManualRequestStatus::Accepted:
    status = "accepted";
    break;
  case OutputManualRequestStatus::Busy:
    status = "busy";
    break;
  case OutputManualRequestStatus::ModeDenied:
    status = "mode-denied";
    break;
  case OutputManualRequestStatus::InvalidRole:
    status = "invalid-role";
    break;
  case OutputManualRequestStatus::InvalidState:
    status = "invalid-state";
    break;
  case OutputManualRequestStatus::InvalidConfiguration:
    break;
  }

  sink_.writeFormatted("manual_output device=%s state=%s accepted=%d status=%s mode=%s endpoint=%u "
                       "sequence=%llu outputs=%s physical_state=unconfirmed\r\n",
                       serviceConsoleRfDeviceName(command.device),
                       serviceConsoleRfStateName(command.state),
                       report.status == OutputManualRequestStatus::Accepted, status,
                       supervisorModeName(report.mode), static_cast<unsigned>(report.endpoint),
                       static_cast<unsigned long long>(report.sequence), outputModeName());
}

} // namespace growbox::app::climate_io::runtime
