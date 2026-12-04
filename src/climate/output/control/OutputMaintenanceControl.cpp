#include "climate/output/control/OutputMaintenanceControl.h"

#include <cstddef>
#include <limits>

namespace growbox::app::output {

OutputMaintenanceControl::OutputMaintenanceControl(
    const OutputPolicyConfig& policy, OutputSupervisorLifecycle& lifecycle,
    OutputAutomationControl& automation_control, OutputLifecycleExecutor& lifecycle_executor,
    OutputStateStore& state_store, OutputSupervisorResolverConfig resolver_config,
    OutputTransport& raw_transport, AsyncMaintenanceTransport* async_transport) noexcept
    : policy_(policy), lifecycle_(lifecycle), automation_control_(automation_control),
      lifecycle_executor_(lifecycle_executor), state_store_(state_store),
      resolver_config_(resolver_config), raw_transport_(raw_transport),
      async_transport_(async_transport) {
  valid_ = validateOutputPolicyConfig(policy_) == OutputPolicyConfigStatus::Ok &&
           lifecycle_.valid() && automation_control_.valid() && lifecycle_executor_.valid() &&
           state_store_.valid() && resolver_config_.count == policy_.count &&
           resolver_config_.count > 0U && resolver_config_.count <= kOutputEndpointCapacity;
  if (!valid_) {
    last_terminal_status_ = OutputMaintenanceStatus::Invalid;
    return;
  }
  for (std::size_t index = 0U; index < policy_.count; ++index) {
    const auto endpoint = policy_.endpoints[index].endpoint;
    if (state_store_.find(endpoint) == nullptr || findBinding(endpoint) == nullptr) {
      valid_ = false;
      last_terminal_status_ = OutputMaintenanceStatus::Invalid;
      return;
    }
  }
}

const OutputSupervisorEndpointBinding*
OutputMaintenanceControl::findBinding(OutputEndpointId endpoint) const noexcept {
  const OutputSupervisorEndpointBinding* found = nullptr;
  for (std::size_t index = 0U; index < resolver_config_.count; ++index) {
    const auto& candidate = resolver_config_.endpoints[index];
    if (candidate.endpoint != endpoint) {
      continue;
    }
    if (found != nullptr) {
      return nullptr;
    }
    found = &candidate;
  }
  return found;
}

const SafetyEndpointConstraint*
OutputMaintenanceControl::findSafety(const SafetyEnvelope& safety,
                                     OutputEndpointId endpoint) noexcept {
  for (const auto& candidate : safety.endpoints) {
    if (safetyConstraintActive(candidate) && candidate.endpoint == endpoint) {
      return &candidate;
    }
  }
  return nullptr;
}

bool OutputMaintenanceControl::safetyVetoes(const SafetyEndpointConstraint* safety,
                                            BinaryOutputState state) noexcept {
  if (safety == nullptr || safety->constraint == SafetyConstraint::Allow) {
    return false;
  }
  if (safety->constraint == SafetyConstraint::Inhibit) {
    return true;
  }
  if (safety->constraint == SafetyConstraint::ForceOff) {
    return state == BinaryOutputState::On;
  }
  if (safety->constraint == SafetyConstraint::ForceOn) {
    return state == BinaryOutputState::Off;
  }
  return true;
}

bool OutputMaintenanceControl::binaryStateValid(BinaryOutputState state) noexcept {
  return state == BinaryOutputState::Off || state == BinaryOutputState::On;
}

std::uint64_t OutputMaintenanceControl::nextSequence() noexcept {
  ++sequence_;
  if (sequence_ == 0U) {
    ++sequence_;
  }
  return sequence_;
}

bool OutputMaintenanceControl::clearPhysicalUncertainty(OutputEndpointId endpoint) noexcept {
  return state_store_.clearPhysicalObservation(endpoint);
}

bool OutputMaintenanceControl::clearPhysicalUncertainty() noexcept {
  for (std::size_t index = 0U; index < policy_.count; ++index) {
    if (!clearPhysicalUncertainty(policy_.endpoints[index].endpoint)) {
      return false;
    }
  }
  return true;
}

void OutputMaintenanceControl::synchronizeBinary(const OutputCommand& command,
                                                 std::uint64_t monotonic_ms) noexcept {
  const auto* binding = findBinding(command.endpoint);
  if (binding != nullptr && binding->binary_policy != nullptr) {
    binding->binary_policy->synchronize(command.state, monotonic_ms);
  }
}

void OutputMaintenanceControl::cancelAsync() noexcept {
  if (async_active_) {
    async_transport_->cancel(async_request_);
    async_active_ = false;
    has_raw_result_ = true;
    last_raw_transport_ = {TransportStatus::Failed, TransportError::IoFailure};
    last_reported_relay_ = PhysicalOutputState::Unknown;
  }
}

void OutputMaintenanceControl::failClosed() noexcept {
  cancelAsync();
  identification_.abort();
  enter_pending_ = false;
  exit_pending_ = false;
  rearm_pending_ = false;
  raw_pending_ = false;
  last_terminal_status_ = OutputMaintenanceStatus::FaultLocked;
  if (lifecycle_.valid() && lifecycle_.mode() != SupervisorMode::FaultLocked) {
    (void)lifecycle_.apply(OutputLifecycleCommand::EnterFault);
  }
}

bool OutputMaintenanceControl::requestEnter() noexcept {
  if (identification_.active() || !valid_ || exit_pending_ || rearm_pending_ || raw_pending_ ||
      enter_pending_) {
    return false;
  }
  if (lifecycle_.mode() == SupervisorMode::MaintenanceLocked) {
    return true;
  }
  if (lifecycle_.maintenanceOnly() && lifecycle_.mode() == SupervisorMode::BootLocked &&
      !automation_control_.transitionActive() && !lifecycle_executor_.active()) {
    enter_pending_ = true;
    last_terminal_status_ = OutputMaintenanceStatus::EnterPending;
    return true;
  }
  if (lifecycle_.mode() == SupervisorMode::Automatic) {
    if (automation_control_.transitionActive() || !automation_control_.requestEnabled(false)) {
      last_terminal_status_ = OutputMaintenanceStatus::Busy;
      return false;
    }
    enter_pending_ = true;
    last_terminal_status_ = OutputMaintenanceStatus::EnterPending;
    return true;
  }
  if (lifecycle_.mode() == SupervisorMode::Disabled && !automation_control_.transitionActive() &&
      !lifecycle_executor_.active()) {
    enter_pending_ = true;
    last_terminal_status_ = OutputMaintenanceStatus::EnterPending;
    return true;
  }
  last_terminal_status_ = OutputMaintenanceStatus::ModeDenied;
  return false;
}

bool OutputMaintenanceControl::requestExit() noexcept {
  if (lifecycle_.maintenanceOnly()) {
    last_terminal_status_ = OutputMaintenanceStatus::ModeDenied;
    return false;
  }
  if (identification_.active() || !valid_ || enter_pending_ || exit_pending_ || rearm_pending_ ||
      raw_pending_) {
    return false;
  }
  if (lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
      automation_control_.transitionActive() || lifecycle_executor_.active()) {
    last_terminal_status_ = OutputMaintenanceStatus::ModeDenied;
    return false;
  }
  exit_pending_ = true;
  last_terminal_status_ = OutputMaintenanceStatus::ExitPending;
  return true;
}

bool OutputMaintenanceControl::requestRaw(OutputEndpointRole role, BinaryOutputState state,
                                          std::uint64_t monotonic_ms) noexcept {
  const auto* endpoint = findOutputPolicyRole(policy_, role);
  return requestRawEndpoint(endpoint ? endpoint->endpoint : kInvalidOutputEndpoint, state,
                            monotonic_ms);
}

bool OutputMaintenanceControl::requestRawEndpoint(OutputEndpointId endpoint,
                                                  BinaryOutputState state,
                                                  std::uint64_t monotonic_ms) noexcept {
  if (identification_.active() || !valid_ || enter_pending_ || exit_pending_ || rearm_pending_ ||
      raw_pending_) {
    last_terminal_status_ = OutputMaintenanceStatus::Busy;
    return false;
  }
  if (lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
      automation_control_.transitionActive() || lifecycle_executor_.active()) {
    last_terminal_status_ = OutputMaintenanceStatus::ModeDenied;
    return false;
  }
  if (!binaryStateValid(state) || !isValidOutputEndpoint(endpoint) ||
      !findOutputPolicyEndpoint(policy_, endpoint)) {
    last_terminal_status_ = OutputMaintenanceStatus::Invalid;
    return false;
  }
  queueRaw(endpoint, state, monotonic_ms);
  return true;
}

bool OutputMaintenanceControl::requestIdentify(OutputEndpointRole role,
                                               std::uint64_t monotonic_ms) noexcept {
  const auto* endpoint = findOutputPolicyRole(policy_, role);
  return requestIdentifyEndpoint(endpoint ? endpoint->endpoint : kInvalidOutputEndpoint,
                                 monotonic_ms);
}

bool OutputMaintenanceControl::requestIdentifyEndpoint(OutputEndpointId endpoint,
                                                       std::uint64_t monotonic_ms) noexcept {
  if (!valid_ || transitionActive() || lifecycle_.mode() != SupervisorMode::MaintenanceLocked)
    return false;
  if (!isValidOutputEndpoint(endpoint) || !findOutputPolicyEndpoint(policy_, endpoint) ||
      !identification_.start(endpoint, monotonic_ms))
    return false;
  has_raw_result_ = false;
  last_raw_transport_ = {};
  last_reported_relay_ = PhysicalOutputState::Unknown;
  last_terminal_status_ = OutputMaintenanceStatus::Ready;
  return true;
}

bool OutputMaintenanceControl::requestCommissioningRaw(OutputEndpointId endpoint,
                                                       BinaryOutputState state,
                                                       std::uint64_t monotonic_ms) noexcept {
  if (findOutputPolicyEndpoint(policy_, endpoint) || state_store_.find(endpoint))
    return false;
  return requestSocketRaw(endpoint, state, async_transport_ && async_transport_->handles(endpoint),
                          monotonic_ms);
}

bool OutputMaintenanceControl::socketTransportReady(OutputEndpointId endpoint,
                                                     bool async) const noexcept {
  if (!valid_ || !lifecycle_.maintenanceOnly() ||
      lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
      automation_control_.transitionActive() || lifecycle_executor_.active() ||
      !isValidOutputEndpoint(endpoint))
    return false;
  const bool assigned = findOutputPolicyEndpoint(policy_, endpoint) != nullptr;
  if (assigned != (state_store_.find(endpoint) != nullptr))
    return false;
  const bool async_owned = async_transport_ && async_transport_->handles(endpoint);
  const bool raw_admitted = raw_transport_.admitsCommissioning(endpoint);
  return async_owned == async &&
         (async_owned ? (!raw_admitted && async_transport_->admitsCommissioning(endpoint))
                      : raw_admitted);
}

bool OutputMaintenanceControl::requestSocketRaw(OutputEndpointId endpoint, BinaryOutputState state,
                                                bool async, std::uint64_t monotonic_ms) noexcept {
  if (transitionActive() || !binaryStateValid(state) || !socketTransportReady(endpoint, async))
    return false;
  queueRaw(endpoint, state, monotonic_ms);
  commissioning_ = findOutputPolicyEndpoint(policy_, endpoint) == nullptr;
  socket_bound_ = true;
  commissioning_async_ = async;
  return true;
}

bool OutputMaintenanceControl::cancelRawRequest(std::uint64_t sequence) noexcept {
  if (!raw_pending_ || identification_.active() || sequence == 0U ||
      sequence != raw_command_.sequence)
    return false;
  failClosed();
  return true;
}

void OutputMaintenanceControl::queueRaw(OutputEndpointId endpoint, BinaryOutputState state,
                                        std::uint64_t monotonic_ms) noexcept {
  commissioning_ = false;
  socket_bound_ = false;
  commissioning_async_ = false;
  raw_command_ = {};
  raw_command_.endpoint = endpoint;
  raw_command_.state = state;
  raw_command_.source = OutputSource::Maintenance;
  raw_command_.reason = OutputReason::MaintenanceRequest;
  raw_command_.sequence = nextSequence();
  raw_command_.due_ms = monotonic_ms;
  raw_pending_ = true;
  has_raw_result_ = false;
  last_raw_transport_ = {};
  last_reported_relay_ = PhysicalOutputState::Unknown;
  last_terminal_status_ = OutputMaintenanceStatus::RawPending;
}

OutputMaintenanceReport OutputMaintenanceControl::tick(std::uint64_t monotonic_ms,
                                                       const SafetyEnvelope& safety) noexcept {
  if (!valid_) {
    last_terminal_status_ = OutputMaintenanceStatus::Invalid;
    return makeReport();
  }
  if (lifecycle_.mode() == SupervisorMode::FaultLocked) {
    cancelAsync();
    identification_.abort();
    enter_pending_ = false;
    exit_pending_ = false;
    rearm_pending_ = false;
    raw_pending_ = false;
    last_terminal_status_ = OutputMaintenanceStatus::FaultLocked;
    return makeReport();
  }

  if (rearm_pending_) {
    if (lifecycle_.mode() == SupervisorMode::Automatic && !automation_control_.transitionActive()) {
      rearm_pending_ = false;
      last_terminal_status_ = OutputMaintenanceStatus::Ready;
    }
    return makeReport();
  }

  if (enter_pending_) {
    if (automation_control_.transitionActive() || lifecycle_executor_.active()) {
      return makeReport();
    }
    if (lifecycle_.mode() == SupervisorMode::MaintenanceLocked) {
      enter_pending_ = false;
      last_terminal_status_ = OutputMaintenanceStatus::Ready;
      return makeReport();
    }
    if (lifecycle_.mode() != SupervisorMode::Disabled &&
        !(lifecycle_.maintenanceOnly() && lifecycle_.mode() == SupervisorMode::BootLocked)) {
      failClosed();
      return makeReport();
    }
    const auto transition = lifecycle_.apply(OutputLifecycleCommand::EnterMaintenance);
    if (transition.status != OutputLifecycleTransitionStatus::Applied ||
        lifecycle_.mode() != SupervisorMode::MaintenanceLocked || !clearPhysicalUncertainty()) {
      failClosed();
      return makeReport();
    }
    enter_pending_ = false;
    last_terminal_status_ = OutputMaintenanceStatus::Ready;
    return makeReport();
  }

  if (exit_pending_) {
    if (lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
        automation_control_.transitionActive() || lifecycle_executor_.active()) {
      failClosed();
      return makeReport();
    }
    const auto transition = lifecycle_.apply(OutputLifecycleCommand::ExitMaintenance);
    if (transition.status != OutputLifecycleTransitionStatus::Applied ||
        lifecycle_.mode() != SupervisorMode::Disabled ||
        !automation_control_.requestEnabled(true)) {
      failClosed();
      return makeReport();
    }
    exit_pending_ = false;
    rearm_pending_ = true;
    last_terminal_status_ = OutputMaintenanceStatus::ExitPending;
    return makeReport();
  }

  if (identification_.due(monotonic_ms) && !raw_pending_) {
    // At entry reject an identification whose initial safety envelope forbids
    // either phase. Later steps still recheck the current safety envelope.
    if (identification_.completed() == 0U &&
        (safetyVetoes(findSafety(safety, identification_.endpoint()), BinaryOutputState::On) ||
         safetyVetoes(findSafety(safety, identification_.endpoint()), BinaryOutputState::Off))) {
      identification_.abort();
      last_terminal_status_ = OutputMaintenanceStatus::SafetyVeto;
      return makeReport();
    }
    queueRaw(identification_.endpoint(), identification_.nextState(), monotonic_ms);
  }

  if (raw_pending_) {
    if (socket_bound_) {
      const auto endpoint = raw_command_.endpoint;
      const bool async_owned = async_transport_ && async_transport_->handles(endpoint);
      const bool raw_admitted = raw_transport_.admitsCommissioning(endpoint);
      if (!lifecycle_.maintenanceOnly() || async_owned != commissioning_async_ ||
          (async_owned ? (raw_admitted || !async_transport_->admitsCommissioning(endpoint))
                       : !raw_admitted)) {
        failClosed();
        return makeReport();
      }
    }
    if (async_active_) {
      if (lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
          lifecycle_.generation() != async_request_.lifecycle_generation ||
          automation_control_.transitionActive() || lifecycle_executor_.active() ||
          monotonic_ms >= async_request_.deadline_ms ||
          safetyVetoes(findSafety(safety, raw_command_.endpoint), raw_command_.state)) {
        failClosed();
        return makeReport();
      }
      AsyncMaintenanceCompletion completion{};
      if (!async_transport_->poll(async_request_, monotonic_ms, completion))
        return makeReport();
      const auto expected_relay = raw_command_.state == BinaryOutputState::On
                                      ? PhysicalOutputState::On
                                      : PhysicalOutputState::Off;
      if ((socket_bound_ && commissioning_async_ && completion.reported_relay != expected_relay) ||
          (completion.reported_relay != PhysicalOutputState::Unknown &&
           completion.reported_relay != expected_relay) ||
          !sameAsyncRequest(async_request_, completion.request) ||
          completion.result.status != TransportStatus::Completed ||
          completion.result.error != TransportError::None) {
        failClosed();
        return makeReport();
      }
      async_active_ = false;
      if (finishRaw(monotonic_ms, completion.result))
        last_reported_relay_ = completion.reported_relay;
      return makeReport();
    }
    if (lifecycle_.mode() != SupervisorMode::MaintenanceLocked ||
        automation_control_.transitionActive() || lifecycle_executor_.active()) {
      identification_.abort();
      raw_pending_ = false;
      last_terminal_status_ = OutputMaintenanceStatus::ModeDenied;
      return makeReport();
    }
    if (safetyVetoes(findSafety(safety, raw_command_.endpoint), raw_command_.state)) {
      identification_.abort();
      raw_pending_ = false;
      has_raw_result_ = false;
      last_raw_transport_ = {};
      last_reported_relay_ = PhysicalOutputState::Unknown;
      last_terminal_status_ = OutputMaintenanceStatus::SafetyVeto;
      return makeReport();
    }
    raw_command_.due_ms = monotonic_ms;
    if (!commissioning_ &&
        (!state_store_.recordDesired(raw_command_) || !state_store_.recordResolved(raw_command_) ||
         !clearPhysicalUncertainty(raw_command_.endpoint))) {
      failClosed();
      return makeReport();
    }
    if (async_transport_ && async_transport_->handles(raw_command_.endpoint)) {
      // Only the isolated maintenance lifecycle may use this initial async
      // boundary. A failed reservation never falls through to synchronous RF.
      const auto timeout_ms = async_transport_->transactionBudgetMs();
      if (!lifecycle_.maintenanceOnly() || timeout_ms == 0U ||
          monotonic_ms > std::numeric_limits<std::uint64_t>::max() - timeout_ms) {
        failClosed();
        return makeReport();
      }
      async_request_ = {raw_command_, lifecycle_.generation(), monotonic_ms + timeout_ms};
      if (!async_transport_->start(async_request_)) {
        failClosed();
        return makeReport();
      }
      async_active_ = true;
      return makeReport();
    }
    if (socket_bound_ && commissioning_async_) {
      failClosed();
      return makeReport();
    }
    const auto tx = raw_transport_.send(raw_command_);
    if (socket_bound_ &&
        (tx.status != TransportStatus::Completed || tx.error != TransportError::None)) {
      has_raw_result_ = true;
      last_raw_transport_ = tx;
      failClosed();
      return makeReport();
    }
    finishRaw(monotonic_ms, tx);
  }
  return makeReport();
}

bool OutputMaintenanceControl::finishRaw(std::uint64_t now, TxResult tx) noexcept {
  if (!commissioning_ && !state_store_.recordAttempt(raw_command_, now, tx)) {
    failClosed();
    return false;
  }
  has_raw_result_ = true;
  last_raw_transport_ = tx;
  raw_pending_ = false;
  if (tx.status == TransportStatus::Completed) {
    if (!commissioning_)
      synchronizeBinary(raw_command_, now);
    identification_.finishStep(now);
    last_terminal_status_ = OutputMaintenanceStatus::Ready;
  } else {
    identification_.abort();
    last_terminal_status_ = OutputMaintenanceStatus::TxFailed;
  }
  return true;
}

OutputMaintenanceReport OutputMaintenanceControl::makeReport() const noexcept {
  OutputMaintenanceReport value{};
  value.status = last_terminal_status_;
  value.mode = lifecycle_.mode();
  value.enter_pending = enter_pending_;
  value.exit_pending = exit_pending_;
  value.rearm_pending = rearm_pending_;
  value.raw_pending = raw_pending_;
  value.has_raw_result = has_raw_result_;
  value.raw_command = raw_command_;
  value.raw_transport = last_raw_transport_;
  value.physical = PhysicalOutputState::Unknown;
  value.reported_relay = last_reported_relay_;
  value.identify_active = identification_.active();
  value.identify_endpoint = identification_.endpoint();
  value.identify_completed = identification_.completed();
  if (!valid_) {
    value.status = OutputMaintenanceStatus::Invalid;
  } else if (value.mode == SupervisorMode::FaultLocked) {
    value.status = OutputMaintenanceStatus::FaultLocked;
  } else if (enter_pending_) {
    value.status = OutputMaintenanceStatus::EnterPending;
  } else if (exit_pending_ || rearm_pending_) {
    value.status = OutputMaintenanceStatus::ExitPending;
  } else if (raw_pending_) {
    value.status = OutputMaintenanceStatus::RawPending;
  }
  return value;
}

OutputMaintenanceReport OutputMaintenanceControl::report() const noexcept {
  return makeReport();
}

} // namespace growbox::app::output
