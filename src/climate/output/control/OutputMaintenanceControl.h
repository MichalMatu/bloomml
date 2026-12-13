#pragma once

#include "climate/output/OutputStateStore.h"
#include "climate/output/OutputTransport.h"
#include "climate/output/control/OutputAutomationControl.h"
#include "climate/output/control/OutputIdentificationSequence.h"
#include "climate/output/transport/AsyncMaintenanceTransport.h"

#include <cstdint>

namespace growbox::app::output {

enum class OutputMaintenanceStatus : std::uint8_t {
  Ready = 0U,
  EnterPending,
  ExitPending,
  RawPending,
  SafetyVeto,
  TxFailed,
  ModeDenied,
  Busy,
  FaultLocked,
  Invalid,
};

struct OutputMaintenanceReport {
  OutputMaintenanceStatus status = OutputMaintenanceStatus::Invalid;
  SupervisorMode mode = SupervisorMode::BootLocked;
  bool enter_pending = false;
  bool exit_pending = false;
  bool rearm_pending = false;
  bool raw_pending = false;
  bool has_raw_result = false;
  OutputCommand raw_command{};
  TxResult raw_transport{};
  PhysicalOutputState physical = PhysicalOutputState::Unknown;
  PhysicalOutputState reported_relay = PhysicalOutputState::Unknown;
  bool identify_active = false;
  OutputEndpointId identify_endpoint{};
  unsigned identify_completed = 0U;
};

class OutputMaintenanceControl final {
public:
  OutputMaintenanceControl(const OutputPolicyConfig& policy, OutputSupervisorLifecycle& lifecycle,
                           OutputAutomationControl& automation_control,
                           OutputLifecycleExecutor& lifecycle_executor,
                           OutputStateStore& state_store,
                           OutputSupervisorResolverConfig resolver_config,
                           OutputTransport& raw_transport,
                           AsyncMaintenanceTransport* async_transport = nullptr) noexcept;

  bool valid() const noexcept {
    return valid_;
  }
  SupervisorMode mode() const noexcept {
    return lifecycle_.mode();
  }
  bool maintenanceOnly() const noexcept {
    return lifecycle_.maintenanceOnly();
  }
  bool transitionActive() const noexcept {
    return enter_pending_ || exit_pending_ || rearm_pending_ || raw_pending_ ||
           identification_.active() || automation_control_.transitionActive() ||
           lifecycle_executor_.active();
  }

  bool canReconfigure() const noexcept {
    return !transitionActive() && !async_active_;
  }
  bool reconfigure(const OutputPolicyConfig& policy,
                   OutputSupervisorResolverConfig config) noexcept {
    if (!canReconfigure() || lifecycle_.mode() != SupervisorMode::BootLocked ||
        validateOutputPolicyConfig(policy) != OutputPolicyConfigStatus::Ok ||
        config.count != policy.count || config.configured_empty != policy.configured_empty ||
        state_store_.configuredCount() != policy.count || !state_store_.valid())
      return false;
    policy_ = policy;
    resolver_config_ = config;
    valid_ = lifecycle_.valid() && automation_control_.valid() && lifecycle_executor_.valid();
    for (std::size_t i = 0; valid_ && i < policy_.count; ++i)
      valid_ = state_store_.find(policy_.endpoints[i].endpoint) &&
               findBinding(policy_.endpoints[i].endpoint);
    raw_command_ = {};
    async_request_ = {};
    has_raw_result_ = false;
    commissioning_ = socket_bound_ = commissioning_async_ = false;
    last_raw_transport_ = {};
    last_reported_relay_ = PhysicalOutputState::Unknown;
    last_terminal_status_ =
        valid_ ? OutputMaintenanceStatus::Ready : OutputMaintenanceStatus::Invalid;
    return valid_;
  }

  bool requestEnter() noexcept;
  bool requestExit() noexcept;
  bool requestRaw(OutputEndpointRole role, BinaryOutputState state,
                  std::uint64_t monotonic_ms) noexcept;
  bool requestIdentify(OutputEndpointRole role, std::uint64_t monotonic_ms) noexcept;
  // Address the configured physical endpoint without using its climate role.
  bool requestRawEndpoint(OutputEndpointId endpoint, BinaryOutputState state,
                          std::uint64_t monotonic_ms) noexcept;
  bool requestIdentifyEndpoint(OutputEndpointId endpoint, std::uint64_t monotonic_ms) noexcept;
  // Cancel only the exact standalone raw request. In-flight effects are
  // uncertain; lock the lifecycle rather than permitting a subsequent write.
  bool cancelRawRequest(std::uint64_t sequence) noexcept;
  // Unassigned physical endpoint, isolated maintenance boot only. Pin the
  // explicitly admitted transport; never fall back or modify role state.
  bool requestCommissioningRaw(OutputEndpointId endpoint, BinaryOutputState state,
                               std::uint64_t monotonic_ms) noexcept;
  // Native socket requests pin the expected transport, including role-bound sockets.
  bool socketTransportReady(OutputEndpointId endpoint, bool async) const noexcept;
  bool requestSocketRaw(OutputEndpointId endpoint, BinaryOutputState state, bool async,
                        std::uint64_t monotonic_ms) noexcept;
  OutputMaintenanceReport tick(std::uint64_t monotonic_ms, const SafetyEnvelope& safety) noexcept;
  OutputMaintenanceReport report() const noexcept;

private:
  const OutputSupervisorEndpointBinding* findBinding(OutputEndpointId endpoint) const noexcept;
  static const SafetyEndpointConstraint* findSafety(const SafetyEnvelope& safety,
                                                    OutputEndpointId endpoint) noexcept;
  static bool safetyVetoes(const SafetyEndpointConstraint* safety,
                           BinaryOutputState state) noexcept;
  static bool binaryStateValid(BinaryOutputState state) noexcept;
  std::uint64_t nextSequence() noexcept;
  bool clearPhysicalUncertainty() noexcept;
  bool clearPhysicalUncertainty(OutputEndpointId endpoint) noexcept;
  void synchronizeBinary(const OutputCommand& command, std::uint64_t monotonic_ms) noexcept;
  OutputMaintenanceReport makeReport() const noexcept;
  void failClosed() noexcept;
  void cancelAsync() noexcept;
  void serviceRaw(std::uint64_t monotonic_ms, const SafetyEnvelope& safety) noexcept;
  bool socketBindingMatches(OutputEndpointId endpoint, bool async) const noexcept;
  bool finishRaw(std::uint64_t now, TxResult result) noexcept;
  void queueRaw(OutputEndpointId endpoint, BinaryOutputState state, std::uint64_t now) noexcept;

  OutputPolicyConfig policy_{};
  OutputSupervisorLifecycle& lifecycle_;
  OutputAutomationControl& automation_control_;
  OutputLifecycleExecutor& lifecycle_executor_;
  OutputStateStore& state_store_;
  OutputSupervisorResolverConfig resolver_config_{};
  OutputTransport& raw_transport_;
  AsyncMaintenanceTransport* async_transport_{};
  AsyncMaintenanceRequest async_request_{};
  bool async_active_{false};
  bool commissioning_{false};
  bool socket_bound_{false};
  bool commissioning_async_{false};
  bool valid_{false};
  bool enter_pending_{false};
  bool exit_pending_{false};
  bool rearm_pending_{false};
  bool raw_pending_{false};
  OutputIdentificationSequence identification_{};
  OutputCommand raw_command_{};
  bool has_raw_result_{false};
  TxResult last_raw_transport_{};
  PhysicalOutputState last_reported_relay_ = PhysicalOutputState::Unknown;
  OutputMaintenanceStatus last_terminal_status_{OutputMaintenanceStatus::Ready};
  std::uint64_t sequence_{0U};
};

} // namespace growbox::app::output
