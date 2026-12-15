#include "climate/output/lifecycle/OutputLifecycleExecutor.h"

#include <cmath>
#include <cstddef>
#include <limits>

namespace growbox::app::output {

OutputLifecycleExecutor::OutputLifecycleExecutor(const OutputPolicyConfig& policy,
                                                 OutputSupervisorLifecycle& lifecycle,
                                                 OutputTransport& transport,
                                                 OutputStateStore& state_store,
                                                 OutputSupervisorResolverConfig resolver_config,
                                                 AsyncMaintenanceTransport* asynchronous) noexcept
    : policy_(policy), lifecycle_(lifecycle), transport_(transport), state_store_(state_store),
      resolver_config_(resolver_config), valid_(validateComposition()),
      asynchronous_(asynchronous) {
  if (!valid_) {
    status_ = OutputLifecycleExecutionStatus::InvalidConfiguration;
  }
}

bool OutputLifecycleExecutor::validateComposition() const noexcept {
  if (validateOutputPolicyConfig(policy_) != OutputPolicyConfigStatus::Ok || !lifecycle_.valid() ||
      !state_store_.valid() || resolver_config_.count != policy_.count ||
      resolver_config_.configured_empty != policy_.configured_empty ||
      state_store_.configuredCount() != policy_.count ||
      resolver_config_.count > kOutputEndpointCapacity) {
    return false;
  }

  for (std::size_t index = 0U; index < policy_.count; ++index) {
    const OutputEndpointId endpoint = policy_.endpoints[index].endpoint;
    if (state_store_.find(endpoint) == nullptr || findBinding(endpoint) == nullptr) {
      return false;
    }
  }
  for (std::size_t index = 0U; index < resolver_config_.count; ++index) {
    if (!isValidOutputEndpoint(resolver_config_.endpoints[index].endpoint)) {
      return false;
    }
    for (std::size_t previous = 0U; previous < index; ++previous) {
      if (resolver_config_.endpoints[previous].endpoint ==
          resolver_config_.endpoints[index].endpoint) {
        return false;
      }
    }
  }
  return true;
}

const OutputSupervisorEndpointBinding*
OutputLifecycleExecutor::findBinding(OutputEndpointId endpoint) const noexcept {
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

bool OutputLifecycleExecutor::timeReached(std::uint64_t now, std::uint64_t due) noexcept {
  constexpr std::uint64_t kHalfRange = std::uint64_t{1U} << 63U;
  return now == due || (now - due) < kHalfRange;
}

bool OutputLifecycleExecutor::scheduleState(const ScheduleIntent& schedule,
                                            OutputEndpointId endpoint,
                                            BinaryOutputState& state) noexcept {
  for (const auto& intent : schedule.endpoints) {
    if (!endpointIntentActive(intent) || intent.endpoint != endpoint) {
      continue;
    }
    if (!std::isfinite(intent.level)) {
      return false;
    }
    state = intent.level >= 0.5F ? BinaryOutputState::On : BinaryOutputState::Off;
    return true;
  }
  return false;
}

std::uint64_t OutputLifecycleExecutor::nextSequence() noexcept {
  ++sequence_;
  if (sequence_ == 0U) {
    ++sequence_;
  }
  return sequence_;
}

void OutputLifecycleExecutor::clearPlan() noexcept {
  steps_ = {};
  cursor_ = 0U;
  terminal_failures_ = 0U;
  has_last_result_ = false;
  last_result_ = {};
}

bool OutputLifecycleExecutor::buildStep(const OutputEndpointPolicy& endpoint,
                                        OutputLifecycleEvent event, std::uint64_t monotonic_ms,
                                        const ScheduleIntent& schedule,
                                        PendingStep& step) noexcept {
  const std::size_t event_index = outputLifecycleEventIndex(event);
  if (event_index >= endpoint.lifecycle.size()) {
    return false;
  }
  const auto& action = endpoint.lifecycle[event_index];
  step = {};
  step.policy = action;
  if (action.action == OutputPolicyAction::NoCommand) {
    return true;
  }

  step.present = true;
  step.command.endpoint = endpoint.endpoint;
  step.command.source = OutputSource::Lifecycle;
  step.command.reason = event == OutputLifecycleEvent::Fault ? OutputReason::FaultContainment
                                                             : OutputReason::LifecyclePolicy;
  step.command.sequence = nextSequence();
  step.command.due_ms = monotonic_ms + static_cast<std::uint64_t>(action.delay_ms);

  switch (action.action) {
  case OutputPolicyAction::ForceOff:
    step.command.state = BinaryOutputState::Off;
    return true;
  case OutputPolicyAction::ForceOn:
    step.command.state = BinaryOutputState::On;
    return true;
  case OutputPolicyAction::ApplySchedule:
    return scheduleState(schedule, endpoint.endpoint, step.command.state);
  case OutputPolicyAction::RestoreLastCommand: {
    const OutputStateEntry* state = state_store_.find(endpoint.endpoint);
    if (state == nullptr || !state->has_successful_command) {
      return false;
    }
    step.command.state = state->last_successful_command.state;
    return true;
  }
  case OutputPolicyAction::NoCommand:
    return true;
  }
  return false;
}

bool OutputLifecycleExecutor::buildPlan(OutputLifecycleEvent event, std::uint64_t monotonic_ms,
                                        const ScheduleIntent& schedule) noexcept {
  clearPlan();
  if (validateOutputPolicyConfig(policy_) != OutputPolicyConfigStatus::Ok) {
    return false;
  }
  for (std::size_t index = 0U; index < policy_.count; ++index) {
    const auto& endpoint = policy_.endpoints[index];
    if (!lifecycle_.maintenanceOnly() && !eligibility_.allows(endpoint.endpoint))
      continue;
    const auto& action = endpoint.lifecycle[outputLifecycleEventIndex(event)];
    if (action.order >= steps_.size()) {
      return false;
    }
    PendingStep built{};
    if (!buildStep(endpoint, event, monotonic_ms, schedule, built)) {
      return false;
    }
    steps_[action.order] = built;
  }
  return true;
}

bool OutputLifecycleExecutor::commandAlreadyCompleted(const OutputCommand& command) const noexcept {
  const OutputStateEntry* state = state_store_.find(command.endpoint);
  return state != nullptr && state->has_successful_command &&
         state->last_successful_command.state == command.state;
}

void OutputLifecycleExecutor::synchronizeBinary(const OutputCommand& command,
                                                std::uint64_t monotonic_ms) noexcept {
  const auto* binding = findBinding(command.endpoint);
  if (binding != nullptr && binding->binary_policy != nullptr) {
    binding->binary_policy->synchronize(command.state, monotonic_ms);
  }
}

const AsyncSupervisorAdmission*
OutputLifecycleExecutor::asyncAdmission(OutputEndpointId endpoint,
                                        std::uint64_t now) const noexcept {
  if (!asynchronous_ || !asynchronous_->admitsLifecycle(endpoint) || lifecycle_.maintenanceOnly() ||
      !async_context_set_ || async_context_ms_ != now || !async_context_.configuration_generation ||
      async_context_.lifecycle_generation != plan_generation_ ||
      async_context_.lifecycle_generation != lifecycle_.generation() ||
      async_context_.mode != lifecycle_.mode())
    return nullptr;
  const AsyncSupervisorAdmission* match = nullptr;
  for (const auto& entry : async_context_.endpoints) {
    if (entry.endpoint != endpoint)
      continue;
    if (match)
      return nullptr;
    match = &entry;
  }
  return match && match->admitted ? match : nullptr;
}

bool OutputLifecycleExecutor::quarantined(OutputEndpointId endpoint) const noexcept {
  for (std::size_t i = 0U; i < policy_.count; ++i)
    if (policy_.endpoints[i].endpoint == endpoint)
      return async_quarantine_[i];
  return true;
}

void OutputLifecycleExecutor::quarantine(const OutputCommand& command, std::uint64_t now,
                                         bool uncertain) noexcept {
  for (std::size_t i = 0U; i < policy_.count; ++i)
    if (policy_.endpoints[i].endpoint == command.endpoint)
      async_quarantine_[i] = true;
  const TxResult tx = uncertain
                          ? TxResult{TransportStatus::Failed, TransportError::IoFailure}
                          : TxResult{TransportStatus::NotAttempted, TransportError::Unavailable};
  (void)state_store_.recordAttempt(command, now, tx);
  (void)state_store_.invalidateCommandTruth(command.endpoint);
  (void)state_store_.clearPhysicalObservation(command.endpoint);
  const auto* binding = findBinding(command.endpoint);
  if (binding && binding->binary_policy)
    binding->binary_policy->invalidate();
  has_last_result_ = true;
  last_result_ = {command, tx, PhysicalOutputState::Unknown};
}

void OutputLifecycleExecutor::cancelAsync(std::uint64_t now) noexcept {
  if (!async_pending_)
    return;
  asynchronous_->cancel(async_request_);
  quarantine(async_request_.command, now < async_last_poll_ms_ ? async_last_poll_ms_ : now, true);
  async_pending_ = false;
  async_request_ = {};
}

void OutputLifecycleExecutor::advanceStep() noexcept {
  read_waiting_ = false;
  ++cursor_;
  while (cursor_ < policy_.count && !steps_[cursor_].present)
    ++cursor_;
  if (cursor_ >= policy_.count)
    finishPlan();
}

void OutputLifecycleExecutor::failAsyncStep(std::uint64_t now) noexcept {
  cancelAsync(now);
  ++terminal_failures_;
  // No retry of an uncertain network effect, even if the configured RF
  // retry count is nonzero. Continue bounded containment for other endpoints.
  if (!containment_active_) {
    (void)beginFaultContainment(now);
    return;
  }
  advanceStep();
}

void OutputLifecycleExecutor::safetyDeferred(std::uint64_t now) noexcept {
  if (async_pending_)
    failAsyncStep(now);
}

void OutputLifecycleExecutor::serviceAsync(PendingStep& step, std::uint64_t now) noexcept {
  const auto* admitted = asyncAdmission(step.command.endpoint, now);
  if (async_pending_) {
    if (!admitted || async_config_generation_ != async_context_.configuration_generation ||
        async_revision_ != admitted->revision || now < async_last_poll_ms_ ||
        now >= async_request_.deadline_ms) {
      failAsyncStep(now);
      return;
    }
    async_last_poll_ms_ = now;
    AsyncMaintenanceCompletion reply{};
    if (!asynchronous_->poll(async_request_, now, reply))
      return;
    const auto command = async_request_.command;
    const auto expected =
        command.state == BinaryOutputState::On ? PhysicalOutputState::On : PhysicalOutputState::Off;
    if (!sameAsyncRequest(async_request_, reply.request) ||
        reply.result.status != TransportStatus::Completed ||
        reply.result.error != TransportError::None || reply.reported_relay != expected ||
        !state_store_.recordAttempt(command, now, reply.result)) {
      failAsyncStep(now);
      return;
    }
    async_pending_ = false;
    async_request_ = {};
    synchronizeBinary(command, now);
    has_last_result_ = true;
    last_result_ = {command, reply.result, PhysicalOutputState::Unknown};
    advanceStep();
    return;
  }
  if (quarantined(step.command.endpoint)) {
    // Preserve the original uncertain attempt; never issue a second write.
    failAsyncStep(now);
    return;
  }
  if (!admitted && asynchronous_->readOnlyBusy() &&
      asynchronous_->admitsLifecycle(step.command.endpoint) && async_context_set_ &&
      async_context_ms_ == now && async_context_.configuration_generation &&
      async_context_.lifecycle_generation == plan_generation_ &&
      async_context_.lifecycle_generation == lifecycle_.generation() &&
      async_context_.mode == lifecycle_.mode()) {
    const AsyncSupervisorAdmission* waiting = nullptr;
    for (const auto& entry : async_context_.endpoints) {
      if (entry.endpoint != step.command.endpoint)
        continue;
      if (waiting) {
        waiting = nullptr;
        break;
      }
      waiting = &entry;
    }
    if (waiting && waiting->read_only_wait) {
      if (!read_waiting_) {
        read_waiting_ = true;
        read_wait_started_ = now;
      }
      if (now >= read_wait_started_ && now - read_wait_started_ < 15000U)
        return;
    }
  }
  read_waiting_ = false;
  auto command = step.command;
  command.due_ms = now; // reservation timestamp, not an old plan delay
  const auto budget = asynchronous_->transactionBudgetMs();
  if (!admitted || !budget || now > std::numeric_limits<std::uint64_t>::max() - budget ||
      !state_store_.recordDesired(command) || !state_store_.recordResolved(command)) {
    quarantine(command, now, false);
    failAsyncStep(now);
    return;
  }
  const AsyncMaintenanceRequest request{command, plan_generation_, now + budget};
  if (!asynchronous_->start(request)) {
    quarantine(command, now, false);
    failAsyncStep(now);
    return;
  }
  ++step.attempts;
  async_request_ = request;
  async_config_generation_ = async_context_.configuration_generation;
  async_revision_ = admitted->revision;
  async_last_poll_ms_ = now;
  async_pending_ = true;
  // A prior successful relay command remains history, not fresh truth while
  // this transaction is outstanding. Do not commit the binary policy yet.
  (void)state_store_.invalidateCommandTruth(command.endpoint);
  (void)state_store_.clearPhysicalObservation(command.endpoint);
}

void OutputLifecycleExecutor::finishPlan() noexcept {
  active_ = false;
  if (containment_active_ ||
      (event_ == OutputLifecycleEvent::Fault && lifecycle_.mode() == SupervisorMode::FaultLocked)) {
    status_ = OutputLifecycleExecutionStatus::FaultLocked;
  } else if (terminal_failures_ != 0U) {
    status_ = OutputLifecycleExecutionStatus::CompletedWithFailures;
  } else {
    status_ = OutputLifecycleExecutionStatus::Completed;
  }
}

void OutputLifecycleExecutor::failClosed(OutputLifecycleExecutionStatus status) noexcept {
  cancelAsync(async_last_poll_ms_);
  active_ = false;
  status_ = status;
  if (lifecycle_.valid() && lifecycle_.mode() != SupervisorMode::FaultLocked) {
    lifecycle_.apply(OutputLifecycleCommand::EnterFault);
  }
}

bool OutputLifecycleExecutor::beginFaultContainment(std::uint64_t monotonic_ms) noexcept {
  if (containment_active_) {
    active_ = false;
    status_ = OutputLifecycleExecutionStatus::FaultLocked;
    return false;
  }

  read_waiting_ = false;
  const auto transition = lifecycle_.apply(OutputLifecycleCommand::EnterFault);
  if (lifecycle_.mode() != SupervisorMode::FaultLocked) {
    active_ = false;
    status_ = OutputLifecycleExecutionStatus::FaultLocked;
    return false;
  }

  event_ = OutputLifecycleEvent::Fault;
  plan_generation_ = lifecycle_.generation();
  containment_active_ = true;
  if (!buildPlan(event_, monotonic_ms, schedule_snapshot_)) {
    active_ = false;
    status_ = OutputLifecycleExecutionStatus::FaultLocked;
    return false;
  }
  active_ = true;
  status_ = OutputLifecycleExecutionStatus::Pending;
  (void)transition;
  return true;
}

bool OutputLifecycleExecutor::start(const OutputLifecycleTransitionReport& transition,
                                    std::uint64_t monotonic_ms,
                                    const ScheduleIntent& schedule) noexcept {
  if (!valid_) {
    status_ = OutputLifecycleExecutionStatus::InvalidConfiguration;
    return false;
  }
  if (active_) {
    status_ = OutputLifecycleExecutionStatus::Busy;
    return false;
  }
  if (transition.status != OutputLifecycleTransitionStatus::Applied ||
      !transition.has_policy_event || transition.generation != lifecycle_.generation() ||
      transition.after != lifecycle_.mode()) {
    status_ = OutputLifecycleExecutionStatus::InvalidTransition;
    return false;
  }

  read_waiting_ = false;
  schedule_snapshot_ = schedule;
  event_ = transition.policy_event;
  plan_generation_ = transition.generation;
  containment_active_ =
      event_ == OutputLifecycleEvent::Fault && lifecycle_.mode() == SupervisorMode::FaultLocked;
  if (!buildPlan(event_, monotonic_ms, schedule_snapshot_)) {
    failClosed(OutputLifecycleExecutionStatus::InvalidPlan);
    return false;
  }
  active_ = true;
  status_ = OutputLifecycleExecutionStatus::Pending;
  return true;
}

OutputLifecycleExecutionReport OutputLifecycleExecutor::tick(std::uint64_t monotonic_ms) noexcept {
  if (!active_) {
    return report();
  }
  // Existing owners can invalidate a plan between ticks. Never send a step
  // under a different lifecycle generation; the current fault policy owns
  // containment, not the superseded schedule or recovery request.
  if (plan_generation_ != lifecycle_.generation()) {
    cancelAsync(monotonic_ms);
    if (containment_active_) {
      failClosed(OutputLifecycleExecutionStatus::FaultLocked);
    } else {
      (void)beginFaultContainment(monotonic_ms);
    }
    return report();
  }

  while (cursor_ < policy_.count && !steps_[cursor_].present) {
    ++cursor_;
  }
  if (cursor_ >= policy_.count) {
    finishPlan();
    return report();
  }

  PendingStep& step = steps_[cursor_];
  if (!timeReached(monotonic_ms, step.command.due_ms)) {
    return report();
  }

  if (asynchronous_ && asynchronous_->handles(step.command.endpoint)) {
    if (async_reader_)
      setAsyncContext(async_reader_(async_reader_context_, monotonic_ms), monotonic_ms);
    serviceAsync(step, monotonic_ms);
    return report();
  }

  if (!step.policy.retransmit && commandAlreadyCompleted(step.command)) {
    const OutputStateEntry* state = state_store_.find(step.command.endpoint);
    const std::uint64_t truth_ms = state == nullptr ? monotonic_ms : state->last_successful_ms;
    synchronizeBinary(step.command, truth_ms);
    ++cursor_;
    while (cursor_ < policy_.count && !steps_[cursor_].present) {
      ++cursor_;
    }
    if (cursor_ >= policy_.count) {
      finishPlan();
    }
    return report();
  }

  if (!state_store_.recordDesired(step.command) || !state_store_.recordResolved(step.command)) {
    failClosed(OutputLifecycleExecutionStatus::InvalidPlan);
    return report();
  }

  const TxResult tx = transport_.send(step.command);
  if (!state_store_.recordAttempt(step.command, monotonic_ms, tx)) {
    failClosed(OutputLifecycleExecutionStatus::InvalidPlan);
    return report();
  }

  ++step.attempts;
  has_last_result_ = true;
  last_result_ = {step.command, tx, PhysicalOutputState::Unknown};

  if (tx.status == TransportStatus::Completed) {
    synchronizeBinary(step.command, monotonic_ms);
    ++cursor_;
    while (cursor_ < policy_.count && !steps_[cursor_].present) {
      ++cursor_;
    }
    if (cursor_ >= policy_.count) {
      finishPlan();
    }
    return report();
  }

  if (step.attempts <= step.policy.max_retries) {
    return report();
  }

  ++terminal_failures_;
  ++cursor_;
  // Stay fault-locked, but attempt the rest of the bounded containment plan.
  // A failed endpoint is not evidence that the remaining endpoints are safe.
  if (!containment_active_ && terminal_failures_ >= policy_.max_transition_failures) {
    beginFaultContainment(monotonic_ms);
    return report();
  }

  while (cursor_ < policy_.count && !steps_[cursor_].present) {
    ++cursor_;
  }
  if (cursor_ >= policy_.count) {
    finishPlan();
  }
  return report();
}

bool OutputLifecycleExecutor::cancelPending(std::uint64_t now) noexcept {
  if (!valid_) {
    return false;
  }
  if (!active_) {
    return true;
  }
  cancelAsync(now);
  clearPlan();
  active_ = false;
  containment_active_ = false;
  status_ = OutputLifecycleExecutionStatus::Idle;
  event_ = OutputLifecycleEvent::Boot;
  return true;
}

OutputLifecycleExecutionReport OutputLifecycleExecutor::report() const noexcept {
  OutputLifecycleExecutionReport value{};
  value.status = status_;
  value.active = active_;
  value.containment_active = containment_active_;
  value.event = event_;
  value.next_order = cursor_;
  value.terminal_failures = terminal_failures_;
  if (active_ && cursor_ < steps_.size()) {
    value.current_attempts = steps_[cursor_].attempts;
  }
  value.has_last_result = has_last_result_;
  value.last_result = last_result_;
  value.async_pending = async_pending_;
  value.async_endpoint = async_pending_ ? async_request_.command.endpoint : kInvalidOutputEndpoint;
  return value;
}

} // namespace growbox::app::output
