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

bool OutputManualControl::generationCurrent() const noexcept {
  return lifecycle_generation_ == lifecycle_.generation() &&
         lifecycle_.mode() == SupervisorMode::Automatic;
}

void OutputManualControl::reconcileGeneration() noexcept {
  if (!generationCurrent()) {
    held_intent_ = {};
    lifecycle_generation_ = lifecycle_.generation();
  }
}

OutputManualRequestReport OutputManualControl::requestHeld(OutputEndpointId endpoint,
                                                           BinaryOutputState state,
                                                           std::uint64_t monotonic_ms) noexcept {
  reconcileGeneration();
  OutputManualRequestReport report{};
  report.mode = lifecycle_.mode();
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
  const auto* binding = findOutputPolicyEndpoint(policy_, endpoint);
  if (!binding || !isValidOutputEndpoint(binding->endpoint)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }
  const auto index = static_cast<std::size_t>(binding - policy_.endpoints.data());
  report.role = binding->role;
  // Index is bounded by the validated policy's endpoint count. One slot per
  // endpoint; neither a new transport nor another output execution owner.
  if (!setEndpointIntent(held_intent_.endpoints[index], binding->endpoint,
                         state == BinaryOutputState::On ? 1.0F : 0.0F)) {
    report.status = OutputManualRequestStatus::InvalidRole;
    return report;
  }
  held_intent_.metadata = {nextSequence(), monotonic_ms, OutputSource::Manual,
                           OutputReason::ManualRequest};
  report.status = OutputManualRequestStatus::Accepted;
  report.endpoint = binding->endpoint;
  report.sequence = held_intent_.metadata.sequence;
  endpoint_revisions_[index] = report.sequence;
  return report;
}

bool OutputManualControl::returnToAuto(OutputEndpointId endpoint) noexcept {
  reconcileGeneration();
  if (!valid_ || !generationCurrent())
    return false;
  const auto* binding = findOutputPolicyEndpoint(policy_, endpoint);
  if (!binding)
    return false;
  const auto index = static_cast<std::size_t>(binding - policy_.endpoints.data());
  held_intent_.endpoints[index] = {};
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
    return OwnerOutputResult{status, endpointMode(command.endpoint)};
  };
  if (!live.output_admitted || !live.boot_id || !live.configuration_generation)
    return result(OwnerOutputStatus::NotAdmitted);
  if (live.now_ms >= command.deadline_ms || command.deadline_ms - live.now_ms > 5000U)
    return result(OwnerOutputStatus::Expired);
  if (command.boot_id != live.boot_id ||
      command.configuration_generation != live.configuration_generation ||
      command.lifecycle_generation != lifecycle_.generation())
    return result(OwnerOutputStatus::StaleContext);
  if (!valid_)
    return result(OwnerOutputStatus::InvalidConfiguration);
  if (!generationCurrent())
    return result(OwnerOutputStatus::ModeDenied);
  const auto* binding = findOutputPolicyEndpoint(policy_, command.endpoint);
  if (!binding || !isValidOutputEndpoint(command.endpoint) || binding->role != command.role)
    return result(OwnerOutputStatus::BindingMismatch);
  if (command.expected_revision != endpointMode(command.endpoint).revision)
    return result(OwnerOutputStatus::StaleRevision);
  if (command.action == OwnerOutputAction::Auto)
    return result(returnToAuto(command.endpoint) ? OwnerOutputStatus::Accepted
                                                 : OwnerOutputStatus::ModeDenied);
  if (command.action != OwnerOutputAction::ManualOff &&
      command.action != OwnerOutputAction::ManualOn)
    return result(OwnerOutputStatus::InvalidAction);
  const auto state = command.action == OwnerOutputAction::ManualOn ? BinaryOutputState::On
                                                                   : BinaryOutputState::Off;
  const auto report = requestHeld(command.endpoint, state, live.now_ms);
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
  return count != 0U;
}

} // namespace growbox::app::output
