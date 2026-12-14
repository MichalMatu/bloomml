#include "climate/output/supervisor/OutputSupervisorExecutor.h"

#include <cstddef>
#include <limits>

namespace growbox::app::output {
namespace {
bool safetyCommand(const OutputCommand& command) noexcept {
  return command.source == OutputSource::Safety &&
         (command.reason == OutputReason::ThermalSafety ||
          (command.reason == OutputReason::FaultContainment &&
           command.state == BinaryOutputState::Off));
}
bool modeAllows(const AsyncSupervisorContext& live, const OutputCommand& command) noexcept {
  if (live.safety_only)
    return live.mode != SupervisorMode::MaintenanceLocked && safetyCommand(command);
  return live.mode == SupervisorMode::Automatic;
}
} // namespace

OutputSupervisorExecutor::OutputSupervisorExecutor(OutputTransport& transport,
                                                   OutputStateStore& state_store,
                                                   OutputSupervisorResolverConfig config,
                                                   AsyncMaintenanceTransport* asynchronous) noexcept
    : transport_(transport), state_store_(state_store), config_(config),
      valid_(validConfig(config_)), asynchronous_(asynchronous) {}

bool OutputSupervisorExecutor::validConfig(const OutputSupervisorResolverConfig& config) noexcept {
  if ((config.count == 0U) != config.configured_empty || config.count > kOutputEndpointCapacity) {
    return false;
  }
  for (std::size_t i = 0U; i < config.count; ++i) {
    if (!isValidOutputEndpoint(config.endpoints[i].endpoint)) {
      return false;
    }
    for (std::size_t j = 0U; j < i; ++j) {
      if (config.endpoints[j].endpoint == config.endpoints[i].endpoint) {
        return false;
      }
    }
  }
  return true;
}

const OutputSupervisorEndpointBinding*
OutputSupervisorExecutor::findBinding(OutputEndpointId endpoint) const noexcept {
  for (std::size_t i = 0U; i < config_.count; ++i) {
    if (config_.endpoints[i].endpoint == endpoint) {
      return &config_.endpoints[i];
    }
  }
  return nullptr;
}

const OutputSupervisorEndpointResolution*
OutputSupervisorExecutor::findResolution(const OutputSupervisorResolution& resolution,
                                         OutputEndpointId endpoint) noexcept {
  for (std::size_t i = 0U; i < resolution.endpoint_count; ++i) {
    if (resolution.endpoints[i].endpoint == endpoint) {
      return &resolution.endpoints[i];
    }
  }
  return nullptr;
}

bool OutputSupervisorExecutor::validateResolution(
    const OutputSupervisorResolution& resolution) const noexcept {
  if (!valid_ || !state_store_.valid() || resolution.endpoint_count > kOutputEndpointCapacity ||
      resolution.plan.size > kOutputEndpointCapacity) {
    return false;
  }

  for (std::size_t i = 0U; i < resolution.endpoint_count; ++i) {
    const auto& endpoint = resolution.endpoints[i];
    if (!isValidOutputEndpoint(endpoint.endpoint) || findBinding(endpoint.endpoint) == nullptr ||
        state_store_.find(endpoint.endpoint) == nullptr) {
      return false;
    }
    for (std::size_t j = 0U; j < i; ++j) {
      if (resolution.endpoints[j].endpoint == endpoint.endpoint) {
        return false;
      }
    }
  }

  for (std::size_t i = 0U; i < resolution.plan.size; ++i) {
    const auto& command = resolution.plan.steps[i];
    if (!outputCommandValid(command) || state_store_.find(command.endpoint) == nullptr) {
      return false;
    }
    for (std::size_t j = 0U; j < i; ++j) {
      if (resolution.plan.steps[j].endpoint == command.endpoint) {
        return false;
      }
    }

    const auto* binding = findBinding(command.endpoint);
    const auto* endpoint = findResolution(resolution, command.endpoint);
    if (binding == nullptr || endpoint == nullptr || !endpoint->has_resolved_state ||
        endpoint->resolved_state != command.state) {
      return false;
    }

    if (binding->binary_policy != nullptr) {
      if (!endpoint->has_policy_proposal || !endpoint->policy_proposal.command_required ||
          endpoint->policy_proposal.held_by_dwell ||
          endpoint->policy_proposal.target != command.state ||
          endpoint->policy_proposal.generation != binding->binary_policy->generation()) {
        return false;
      }
    } else if (endpoint->has_policy_proposal) {
      return false;
    }
  }
  return true;
}

bool OutputSupervisorExecutor::execute(const OutputSupervisorResolution& resolution,
                                       std::uint64_t attempted_ms,
                                       ExecutionReport& report) noexcept {
  report = {};
  if (pending_.active || !validateResolution(resolution))
    return false;
  if (asynchronous_)
    for (std::size_t i = 0U; i < resolution.plan.size; ++i)
      if (asynchronous_->handles(resolution.plan.steps[i].endpoint))
        return false; // never fall back to a synchronous send for an async owner
  return executeSync(resolution, attempted_ms, report);
}

bool OutputSupervisorExecutor::executeSync(const OutputSupervisorResolution& resolution,
                                           std::uint64_t attempted_ms,
                                           ExecutionReport& report) noexcept {
  report = {};
  if (!validateResolution(resolution)) {
    return false;
  }

  bool internal_ok = true;
  for (std::size_t i = 0U; i < resolution.plan.size; ++i) {
    const auto& command = resolution.plan.steps[i];
    const auto* binding = findBinding(command.endpoint);
    const auto* endpoint = findResolution(resolution, command.endpoint);
    if (binding == nullptr || endpoint == nullptr) {
      return false;
    }

    if (!state_store_.recordResolved(command)) {
      return false;
    }

    const TxResult result = transport_.send(command);
    if (!state_store_.recordAttempt(command, attempted_ms, result)) {
      internal_ok = false;
    }

    if (binding->binary_policy != nullptr) {
      const bool completed = result.status == TransportStatus::Completed;
      if (!binding->binary_policy->commit(endpoint->policy_proposal, completed)) {
        internal_ok = false;
      }
    }

    ExecutionStepResult step{};
    step.command = command;
    step.transport = result;
    step.physical = PhysicalOutputState::Unknown;
    if (!appendExecutionResult(report, step)) {
      internal_ok = false;
    }
  }

  return internal_ok;
}

const AsyncSupervisorAdmission*
OutputSupervisorExecutor::admission(const AsyncSupervisorContext& live,
                                    OutputEndpointId endpoint) const noexcept {
  const AsyncSupervisorAdmission* found = nullptr;
  for (const auto& entry : live.endpoints) {
    if (entry.endpoint != endpoint)
      continue;
    if (found)
      return nullptr;
    found = &entry;
  }
  return found && found->admitted ? found : nullptr;
}

bool OutputSupervisorExecutor::current(const OutputSupervisorResolution& resolution,
                                       const AsyncSupervisorContext& live,
                                       std::uint64_t now_ms) const noexcept {
  const auto& request = pending_.request;
  const auto endpoint = request.command.endpoint;
  const auto* admitted = admission(live, endpoint);
  const auto* selected = findResolution(resolution, endpoint);
  const auto* binding = findBinding(endpoint);
  if (!admitted || !selected || !binding || !asynchronous_ ||
      !asynchronous_->admitsSupervisor(endpoint) || !modeAllows(live, request.command) ||
      live.configuration_generation != pending_.configuration_generation ||
      live.lifecycle_generation != request.lifecycle_generation ||
      admitted->revision != pending_.revision || now_ms < pending_.last_poll_ms ||
      now_ms >= request.deadline_ms || !selected->has_selected_input || selected->inhibited ||
      !selected->has_resolved_state || selected->held_by_dwell ||
      selected->resolved_state != request.command.state ||
      selected->source != request.command.source || selected->reason != request.command.reason)
    return false;
  // Check current arbitration and policy generation before every RPC poll.
  // Climate sequences can advance each tick; the endpoint owner revision fences
  // manual/auto changes even when the requested binary state is unchanged.
  if (pending_.has_policy)
    return binding->binary_policy && selected->has_policy_proposal &&
           selected->policy_proposal.command_required &&
           binding->binary_policy->generation() == pending_.proposal.generation;
  return !binding->binary_policy;
}

AsyncSupervisorEvent OutputSupervisorExecutor::failPending(std::uint64_t now_ms,
                                                           bool same_owner) noexcept {
  const auto command = pending_.request.command;
  asynchronous_->cancel(pending_.request);
  pending_ = {};
  async_faulted_ = true;
  // Preserve the original uncertain endpoint; safety commands for another
  // independently qualified channel are not permission to retry this one.
  for (std::size_t i = 0U; i < config_.count; ++i)
    if (config_.endpoints[i].endpoint == command.endpoint)
      safety_quarantine_[i] = true;
  if (same_owner) {
    (void)state_store_.recordAttempt(command, now_ms,
                                     {TransportStatus::Failed, TransportError::IoFailure});
    (void)state_store_.invalidateCommandTruth(command.endpoint);
    (void)state_store_.clearPhysicalObservation(command.endpoint);
    const auto* binding = findBinding(command.endpoint);
    if (binding && binding->binary_policy)
      binding->binary_policy->invalidate();
  }
  return {AsyncSupervisorStatus::CancelledUncertain, command, PhysicalOutputState::Unknown};
}

AsyncSupervisorEvent OutputSupervisorExecutor::cancelPending(std::uint64_t now_ms) noexcept {
  return pending_.active ? failPending(now_ms, true) : AsyncSupervisorEvent{};
}

AsyncSupervisorEvent
OutputSupervisorExecutor::advanceAsync(const OutputSupervisorResolution& resolution,
                                       const AsyncSupervisorContext& live,
                                       std::uint64_t now_ms) noexcept {
  if (pending_.active) {
    const bool same_owner = live.configuration_generation == pending_.configuration_generation &&
                            live.lifecycle_generation == pending_.request.lifecycle_generation;
    if (!current(resolution, live, now_ms))
      return failPending(now_ms, same_owner);
    pending_.last_poll_ms = now_ms;
    AsyncMaintenanceCompletion reply{};
    if (!asynchronous_->poll(pending_.request, now_ms, reply))
      return {AsyncSupervisorStatus::Pending, pending_.request.command};
    const auto command = pending_.request.command;
    const auto expected =
        command.state == BinaryOutputState::On ? PhysicalOutputState::On : PhysicalOutputState::Off;
    if (!sameAsyncRequest(pending_.request, reply.request) ||
        reply.result.status != TransportStatus::Completed ||
        reply.result.error != TransportError::None || reply.reported_relay != expected)
      return failPending(now_ms, same_owner);
    const auto* binding = findBinding(command.endpoint);
    if (pending_.has_policy) {
      auto proposal = pending_.proposal;
      // Dwell starts at correlated completion, not the earlier reservation.
      proposal.proposed_at_ms = now_ms;
      if (!binding || !binding->binary_policy || !binding->binary_policy->commit(proposal, true))
        return failPending(now_ms, same_owner);
    }
    if (!state_store_.recordAttempt(command, now_ms, reply.result))
      return failPending(now_ms, same_owner);
    pending_ = {};
    return {AsyncSupervisorStatus::Completed, command, reply.reported_relay};
  }
  if (async_faulted_ && !live.safety_only)
    return {AsyncSupervisorStatus::FaultLocked};
  // Safety first, then ordinary requests. Do not retry an uncertain endpoint.
  // Non-safety requests remain denied in the explicit safety-only context.
  bool blocked_safety = false;
  AsyncSupervisorEvent deferred{};
  for (unsigned priority = 0U; priority < 2U; ++priority) {
    for (std::size_t i = 0U; i < resolution.plan.size; ++i) {
      const auto& command = resolution.plan.steps[i];
      if (!asynchronous_->handles(command.endpoint) || safetyCommand(command) != (priority == 0U) ||
          (live.safety_only && !safetyCommand(command)))
        continue;
      if (async_faulted_) {
        bool blocked = false;
        for (std::size_t j = 0U; j < config_.count; ++j)
          if (config_.endpoints[j].endpoint == command.endpoint && safety_quarantine_[j])
            blocked = true;
        if (blocked || !asynchronous_->admitsSupervisor(command.endpoint)) {
          blocked_safety = true;
          continue;
        }
      }
      const auto* admitted = admission(live, command.endpoint);
      if (!admitted && asynchronous_->readOnlyBusy() &&
          asynchronous_->admitsSupervisor(command.endpoint) && modeAllows(live, command) &&
          live.configuration_generation && live.lifecycle_generation && command.due_ms == now_ms) {
        const AsyncSupervisorAdmission* waiting = nullptr;
        for (const auto& entry : live.endpoints) {
          if (entry.endpoint != command.endpoint)
            continue;
          if (waiting) {
            waiting = nullptr;
            break;
          }
          waiting = &entry;
        }
        if (waiting && waiting->read_only_wait) {
          if (read_wait_endpoint_ != command.endpoint ||
              read_wait_config_ != live.configuration_generation ||
              read_wait_lifecycle_ != live.lifecycle_generation) {
            read_wait_endpoint_ = command.endpoint;
            read_wait_started_ = now_ms;
            read_wait_config_ = live.configuration_generation;
            read_wait_lifecycle_ = live.lifecycle_generation;
          }
          if (now_ms >= read_wait_started_ && now_ms - read_wait_started_ < 15000U)
            return {AsyncSupervisorStatus::DeferredReadOnly, command};
        }
      }
      read_wait_endpoint_ = kInvalidOutputEndpoint;
      // Only a new manual ON with no competing energization may wait
      // beyond the transient probe reservation. Climate can carry safety
      // demands even when its source is not Safety. Keep those unchanged.
      // Completed OFF is command history, not present physical truth.
      bool sole_energization = true;
      for (std::size_t n = 0U; n < resolution.plan.size; ++n)
        if (n != i && resolution.plan.steps[n].state == BinaryOutputState::On)
          sole_energization = false;
      if (!admitted && !live.safety_only && priority == 1U && sole_energization &&
          command.source == OutputSource::Manual && command.state == BinaryOutputState::On &&
          asynchronous_->admitsSupervisor(command.endpoint) && modeAllows(live, command) &&
          live.configuration_generation && live.lifecycle_generation && command.due_ms == now_ms) {
        const AsyncSupervisorAdmission* waiting = nullptr;
        for (const auto& entry : live.endpoints) {
          if (entry.endpoint != command.endpoint)
            continue;
          if (waiting) {
            waiting = nullptr;
            break;
          }
          waiting = &entry;
        }
        const auto* state = state_store_.find(command.endpoint);
        if (waiting && waiting->read_only_wait && state && state->has_attempt &&
            state->has_successful_command && !state->last_successful_restored &&
            state->last_successful_command.state == BinaryOutputState::Off &&
            state->last_attempt.state == BinaryOutputState::Off &&
            state->last_transport.status == TransportStatus::Completed &&
            state->last_transport.error == TransportError::None &&
            state->last_attempt_ms == state->last_successful_ms) {
          deferred = {AsyncSupervisorStatus::DeferredReadOnly, command};
          continue;
        }
      }
      const auto budget = asynchronous_->transactionBudgetMs();
      if (!admitted || !asynchronous_->admitsSupervisor(command.endpoint) ||
          !modeAllows(live, command) || !live.configuration_generation ||
          !live.lifecycle_generation || command.due_ms > now_ms || command.due_ms != now_ms ||
          !budget || now_ms > std::numeric_limits<std::uint64_t>::max() - budget)
        return {AsyncSupervisorStatus::NotAdmitted, command};
      const auto* endpoint = findResolution(resolution, command.endpoint);
      const AsyncMaintenanceRequest request{command, live.lifecycle_generation, now_ms + budget};
      if (!state_store_.recordResolved(command))
        return {AsyncSupervisorStatus::NotAdmitted, command};
      if (!asynchronous_->start(request))
        return {AsyncSupervisorStatus::NotAdmitted, command};
      pending_ = {request,
                  endpoint->policy_proposal,
                  live.configuration_generation,
                  admitted->revision,
                  now_ms,
                  endpoint->has_policy_proposal,
                  true};
      return {AsyncSupervisorStatus::Pending, command};
    }
  }
  read_wait_endpoint_ = kInvalidOutputEndpoint;
  if (blocked_safety || async_faulted_)
    return {AsyncSupervisorStatus::FaultLocked};
  return deferred;
}

bool OutputSupervisorExecutor::executeMixed(const OutputSupervisorResolution& resolution,
                                            std::uint64_t now_ms,
                                            const AsyncSupervisorContext& live,
                                            ExecutionReport& synchronous,
                                            AsyncSupervisorEvent& asynchronous) noexcept {
  synchronous = {};
  asynchronous = {};
  if (!asynchronous_)
    return execute(resolution, now_ms, synchronous);
  if (!validateResolution(resolution)) {
    if (pending_.active)
      asynchronous = failPending(
          now_ms, live.configuration_generation == pending_.configuration_generation &&
                      live.lifecycle_generation == pending_.request.lifecycle_generation);
    return false;
  }
  // Reuse the unchanged synchronous executor for all other endpoints.
  auto sync = resolution;
  sync.plan = {};
  for (std::size_t i = 0U; i < resolution.plan.size; ++i)
    if (!asynchronous_->handles(resolution.plan.steps[i].endpoint) &&
        (!live.safety_only || safetyCommand(resolution.plan.steps[i])))
      (void)appendOutputCommand(sync.plan, resolution.plan.steps[i]);
  // Cancel stale asynchronous work before executing another current plan.
  asynchronous = advanceAsync(resolution, live, now_ms);
  return executeSync(sync, now_ms, synchronous);
}

} // namespace growbox::app::output
