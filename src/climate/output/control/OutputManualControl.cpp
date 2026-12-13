#include "climate/output/control/OutputManualControl.h"

namespace growbox::app::output {

OutputManualControl::OutputManualControl(const OutputPolicyConfig& policy,
                                         const OutputSupervisorLifecycle& lifecycle) noexcept
    : policy_(policy), lifecycle_(lifecycle), lifecycle_generation_(lifecycle.generation()),
      valid_(validateOutputPolicyConfig(policy_) == OutputPolicyConfigStatus::Ok &&
             lifecycle_.valid()) {}

bool OutputManualControl::validState(BinaryOutputState state) noexcept {
  return state == BinaryOutputState::Off || state == BinaryOutputState::On;
}

std::uint64_t OutputManualControl::nextSequence() noexcept {
  ++sequence_;
  if (sequence_ == 0U) {
    ++sequence_;
  }
  return sequence_;
}

OutputManualRequestReport OutputManualControl::request(OutputEndpointRole role,
                                                       BinaryOutputState state,
                                                       std::uint64_t monotonic_ms) noexcept {
  reconcileGeneration();
  OutputManualRequestReport report{};
  report.mode = lifecycle_.mode();
  report.role = role;
  report.state = state;

  if (!valid_) {
    report.status = OutputManualRequestStatus::InvalidConfiguration;
    return report;
  }
  if (!validState(state)) {
    report.status = OutputManualRequestStatus::InvalidState;
    return report;
  }
  if (lifecycle_.mode() != SupervisorMode::Automatic) {
    report.status = OutputManualRequestStatus::ModeDenied;
    return report;
  }
  if (pending_) {
    report.status = OutputManualRequestStatus::Busy;
    return report;
  }

  const OutputEndpointPolicy* endpoint = findOutputPolicyRole(policy_, role);
  if (endpoint == nullptr || !isValidOutputEndpoint(endpoint->endpoint)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }

  if (held(role)) {
    report.status = OutputManualRequestStatus::Busy;
    return report;
  }

  ManualIntent intent{};
  intent.metadata.sequence = nextSequence();
  intent.metadata.monotonic_ms = monotonic_ms;
  intent.metadata.source = OutputSource::Manual;
  intent.metadata.reason = OutputReason::ManualRequest;
  if (!setEndpointIntent(intent.endpoints[0], endpoint->endpoint,
                         state == BinaryOutputState::On ? 1.0F : 0.0F)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }

  endpoint_revisions_[static_cast<std::size_t>(endpoint - policy_.endpoints.data())] =
      intent.metadata.sequence;
  pending_intent_ = intent;
  pending_ = true;
  report.status = OutputManualRequestStatus::Accepted;
  report.endpoint = endpoint->endpoint;
  report.sequence = intent.metadata.sequence;
  return report;
}

bool OutputManualControl::generationCurrent() const noexcept {
  return lifecycle_generation_ == lifecycle_.generation() &&
         lifecycle_.mode() == SupervisorMode::Automatic;
}

void OutputManualControl::reconcileGeneration() noexcept {
  if (!generationCurrent()) {
    pending_intent_ = {};
    held_intent_ = {};
    pending_ = false;
    lifecycle_generation_ = lifecycle_.generation();
  }
}

bool OutputManualControl::held(OutputEndpointRole role) const noexcept {
  if (!valid_ || !generationCurrent())
    return false;
  const auto* binding = findOutputPolicyRole(policy_, role);
  if (!binding)
    return false;
  for (const auto& ep : held_intent_.endpoints)
    if (endpointIntentActive(ep) && ep.endpoint == binding->endpoint)
      return true;
  return false;
}

OutputManualRequestReport OutputManualControl::requestHeld(OutputEndpointRole role,
                                                           BinaryOutputState state,
                                                           std::uint64_t monotonic_ms) noexcept {
  reconcileGeneration();
  OutputManualRequestReport report{};
  report.mode = lifecycle_.mode();
  report.role = role;
  report.state = state;
  if (!valid_)
    return report;
  if (!validState(state)) {
    report.status = OutputManualRequestStatus::InvalidState;
    return report;
  }
  if (!generationCurrent()) {
    report.status = OutputManualRequestStatus::ModeDenied;
    return report;
  }
  const auto* binding = findOutputPolicyRole(policy_, role);
  if (!binding || !isValidOutputEndpoint(binding->endpoint)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }
  const auto index = static_cast<std::size_t>(binding - policy_.endpoints.data());
  // Index is bounded by the validated policy's endpoint count. One slot per
  // endpoint; neither a new transport nor another output execution owner.
  if (!setEndpointIntent(held_intent_.endpoints[index], binding->endpoint,
                         state == BinaryOutputState::On ? 1.0F : 0.0F)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }
  if (pending_ && pending_intent_.endpoints[0].endpoint == binding->endpoint) {
    pending_intent_ = {};
    pending_ = false;
  }
  held_intent_.metadata = {nextSequence(), monotonic_ms, OutputSource::Manual,
                           OutputReason::ManualRequest};
  report.status = OutputManualRequestStatus::Accepted;
  report.endpoint = binding->endpoint;
  report.sequence = held_intent_.metadata.sequence;
  endpoint_revisions_[index] = report.sequence;
  return report;
}

bool OutputManualControl::returnToAuto(OutputEndpointRole role) noexcept {
  reconcileGeneration();
  if (!valid_ || !generationCurrent())
    return false;
  const auto* binding = findOutputPolicyRole(policy_, role);
  if (!binding)
    return false;
  const auto index = static_cast<std::size_t>(binding - policy_.endpoints.data());
  held_intent_.endpoints[index] = {};
  if (pending_ && pending_intent_.endpoints[0].endpoint == binding->endpoint) {
    pending_intent_ = {};
    pending_ = false;
  }
  // Every accepted owner mutation invalidates older compare-and-set commands.
  endpoint_revisions_[index] = nextSequence();
  // Release only this endpoint; next cycle selects current schedule/climate.
  return true;
}

OwnerOutputMode OutputManualControl::ownerMode(OutputEndpointRole role) const noexcept {
  const auto* binding = valid_ ? findOutputPolicyRole(policy_, role) : nullptr;
  return endpointMode(binding ? binding->endpoint : kInvalidOutputEndpoint);
}

OwnerOutputMode OutputManualControl::endpointMode(OutputEndpointId endpoint) const noexcept {
  OwnerOutputMode result{};
  result.lifecycle_generation = lifecycle_.generation();
  const auto* binding = valid_ ? findOutputPolicyEndpoint(policy_, endpoint) : nullptr;
  if (!binding || !isValidOutputEndpoint(endpoint))
    return result;
  result.revision =
      endpoint_revisions_[static_cast<std::size_t>(binding - policy_.endpoints.data())];
  result.endpoint = endpoint;
  result.valid = generationCurrent();
  if (result.valid) {
    for (const auto& ep : held_intent_.endpoints)
      if (endpointIntentActive(ep) && ep.endpoint == result.endpoint) {
        result.manual = true;
        result.requested = ep.level > 0.0F ? BinaryOutputState::On : BinaryOutputState::Off;
      }
  }
  return result;
}

OwnerOutputResult OutputManualControl::applyOwnerCommand(const OwnerOutputCommand& command,
                                                         const OwnerOutputContext& live) noexcept {
  reconcileGeneration();
  const auto result = [&](OwnerOutputStatus status) {
    return OwnerOutputResult{status, ownerMode(command.role)};
  };
  if (!live.output_admitted || !live.boot_id || !live.configuration_generation ||
      !live.session_epoch)
    return result(OwnerOutputStatus::NotAdmitted);
  if (live.now_ms >= command.deadline_ms || command.deadline_ms - live.now_ms > 5000U)
    return result(OwnerOutputStatus::Expired);
  if (command.boot_id != live.boot_id ||
      command.configuration_generation != live.configuration_generation ||
      command.session_epoch != live.session_epoch ||
      command.lifecycle_generation != lifecycle_.generation())
    return result(OwnerOutputStatus::StaleContext);
  if (!valid_)
    return result(OwnerOutputStatus::InvalidConfiguration);
  if (!generationCurrent())
    return result(OwnerOutputStatus::ModeDenied);
  const auto* binding = findOutputPolicyRole(policy_, command.role);
  if (!binding || !isValidOutputEndpoint(command.endpoint) || binding->endpoint != command.endpoint)
    return result(OwnerOutputStatus::BindingMismatch);
  if (command.expected_revision != endpointMode(command.endpoint).revision)
    return result(OwnerOutputStatus::StaleRevision);
  if (command.action == OwnerOutputAction::Auto)
    return result(returnToAuto(command.role) ? OwnerOutputStatus::Accepted
                                             : OwnerOutputStatus::ModeDenied);
  if (command.action != OwnerOutputAction::ManualOff &&
      command.action != OwnerOutputAction::ManualOn)
    return result(OwnerOutputStatus::InvalidAction);
  const auto state = command.action == OwnerOutputAction::ManualOn ? BinaryOutputState::On
                                                                   : BinaryOutputState::Off;
  const auto report = requestHeld(command.role, state, live.now_ms);
  return result(report.status == OutputManualRequestStatus::Accepted
                    ? OwnerOutputStatus::Accepted
                    : OwnerOutputStatus::InvalidConfiguration);
}

bool OutputManualControl::consume(ManualIntent& intent) noexcept {
  intent = {};
  reconcileGeneration();
  if (!valid_ || !generationCurrent())
    return false;
  std::size_t count = 0U;
  for (const auto& ep : held_intent_.endpoints)
    if (endpointIntentActive(ep))
      intent.endpoints[count++] = ep;
  if (count != 0U)
    intent.metadata = held_intent_.metadata;
  if (pending_) {
    // Legacy request is accepted only for an endpoint without a held override.
    if (count < intent.endpoints.size()) {
      intent.endpoints[count++] = pending_intent_.endpoints[0];
      if (pending_intent_.metadata.sequence > intent.metadata.sequence)
        intent.metadata = pending_intent_.metadata;
    }
    pending_intent_ = {};
    pending_ = false;
  }
  return count != 0U;
}

} // namespace growbox::app::output
