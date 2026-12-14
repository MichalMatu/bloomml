#pragma once

#include "climate/output/control/OutputManualControl.h"
#include "climate/output/transport/AsyncMaintenanceTransport.h"
#include "climate/runtime/admin/OwnerOutputMailbox.h"

namespace growbox::app::climate_io::runtime {

// The existing activation/physical owner must supply this live generation and
// independent, endpoint-specific qualification. No browser/session value can
// populate it. Null or missing qualification is always denied.
struct RuntimeOutputAdmission {
  using Qualified = bool (*)(const void*, output::OutputEndpointId, std::uint64_t,
                             std::uint64_t) noexcept;
  std::uint64_t boot_id{};
  std::uint64_t configuration_generation{};
  Qualified qualified{};
  const void* context{};

  bool permits(output::OutputEndpointId endpoint, std::uint64_t now) const noexcept {
    return boot_id && configuration_generation && qualified &&
           output::isValidOutputEndpoint(endpoint) &&
           qualified(context, endpoint, configuration_generation, now);
  }
};

struct RuntimeOwnerCommandIngress {
  admin::OwnerOutputMailbox* mailbox{};
  const admin::SessionAdmissionMailbox* sessions{};
  std::uint64_t (*live_service)(const void*) noexcept = nullptr;
  const void* context{};
};

inline output::AsyncSupervisorContext makeRuntimeAsyncContext(
    const output::OutputPolicyConfig& policy, const output::OutputSupervisorLifecycle& lifecycle,
    const output::OutputManualControl& manual, const output::AsyncMaintenanceTransport* port,
    const RuntimeOutputAdmission* admission, bool transport_ready, bool safety_valid, bool normal,
    std::uint64_t now) noexcept {
  output::AsyncSupervisorContext result{};
  result.mode = lifecycle.mode();
  result.lifecycle_generation = lifecycle.generation();
  if (!port || !admission || !admission->boot_id || !admission->configuration_generation ||
      !transport_ready || !safety_valid || !lifecycle.valid() || lifecycle.maintenanceOnly() ||
      !manual.valid() ||
      output::validateOutputPolicyConfig(policy) != output::OutputPolicyConfigStatus::Ok ||
      (normal && result.mode != output::SupervisorMode::Automatic))
    return result;
  result.configuration_generation = admission->configuration_generation;
  for (std::size_t i = 0U; i < policy.count; ++i) {
    const auto endpoint = policy.endpoints[i].endpoint;
    const auto mode = manual.endpointMode(endpoint);
    const bool qualified =
        mode.endpoint == endpoint && mode.lifecycle_generation == result.lifecycle_generation &&
        (!normal || mode.valid) && port->handles(endpoint) &&
        (normal ? port->admitsSupervisor(endpoint) : port->admitsLifecycle(endpoint)) &&
        admission->permits(endpoint, now);
    const bool fresh = qualified && port->hasFreshEvidence(endpoint, now);
    result.endpoints[i] = {endpoint, mode.revision, fresh,
                           qualified && (port->readOnlyBusy() || (normal && !fresh))};
  }
  return result;
}

} // namespace growbox::app::climate_io::runtime
