#include "climate/output/lifecycle/OutputRuntimeLifecycleControl.h"

namespace growbox::app::output {

OutputRuntimeLifecycleControl::OutputRuntimeLifecycleControl(
    OutputSupervisorLifecycle& lifecycle, OutputLifecycleExecutor& executor) noexcept
    : lifecycle_(lifecycle), executor_(executor),
      requested_enabled_(lifecycle_.mode() == SupervisorMode::Automatic),
      valid_(lifecycle_.valid() && executor_.valid()) {}

bool OutputRuntimeLifecycleControl::start(OutputLifecycleCommand command,
                                          OutputRuntimeLifecycleOperation operation,
                                          std::uint64_t monotonic_ms,
                                          const ScheduleIntent& schedule) noexcept {
  if (!valid_ || transitionActive() || executor_.active()) {
    return false;
  }
  const auto transition = lifecycle_.apply(command);
  if (transition.status != OutputLifecycleTransitionStatus::Applied ||
      !transition.has_policy_event || !executor_.start(transition, monotonic_ms, schedule)) {
    if (operation == OutputRuntimeLifecycleOperation::Boot &&
        lifecycle_.mode() == SupervisorMode::Arming) {
      (void)lifecycle_.apply(OutputLifecycleCommand::ArmingFailed);
    }
    return false;
  }
  operation_ = operation;
  return true;
}

bool OutputRuntimeLifecycleControl::beginBoot(std::uint64_t monotonic_ms,
                                              const ScheduleIntent& schedule) noexcept {
  if (lifecycle_.mode() != SupervisorMode::BootLocked) {
    return false;
  }
  return start(OutputLifecycleCommand::BeginArming, OutputRuntimeLifecycleOperation::Boot,
               monotonic_ms, schedule);
}

bool OutputRuntimeLifecycleControl::requestFault(std::uint64_t monotonic_ms,
                                                 const ScheduleIntent& schedule) noexcept {
  if (!valid_) {
    return false;
  }
  if (operation_ == OutputRuntimeLifecycleOperation::Fault) {
    return true;
  }
  if (lifecycle_.mode() == SupervisorMode::FaultLocked) {
    return true;
  }
  if (!executor_.cancelPending(monotonic_ms)) {
    return false;
  }
  operation_ = OutputRuntimeLifecycleOperation::None;
  requested_enabled_ = request_pending_ = arming_completion_pending_ = false;
  return start(OutputLifecycleCommand::EnterFault, OutputRuntimeLifecycleOperation::Fault,
               monotonic_ms, schedule);
}

void OutputRuntimeLifecycleControl::finalizeCompletedOperation() noexcept {
  const auto completed = operation_;
  operation_ = OutputRuntimeLifecycleOperation::None;

  if (completed == OutputRuntimeLifecycleOperation::Boot) {
    if ((executor_.status() == OutputLifecycleExecutionStatus::Completed ||
         executor_.status() == OutputLifecycleExecutionStatus::CompletedWithFailures) &&
        lifecycle_.mode() == SupervisorMode::Arming) {
      const auto transition = lifecycle_.apply(OutputLifecycleCommand::ArmingSucceeded);
      boot_completed_ = transition.status == OutputLifecycleTransitionStatus::Applied ||
                        transition.status == OutputLifecycleTransitionStatus::NoChange;
      requested_enabled_ = boot_completed_;
    } else if (lifecycle_.mode() == SupervisorMode::Arming) {
      (void)lifecycle_.apply(OutputLifecycleCommand::ArmingFailed);
    }
    return;
  }

  // Fault execution intentionally leaves the lifecycle in FaultLocked.
}

OutputRuntimeLifecycleReport
OutputRuntimeLifecycleControl::makeReport(bool safety_deferred) const noexcept {
  OutputRuntimeLifecycleReport value{};
  value.mode = lifecycle_.mode();
  value.operation = operation_;
  value.active = transitionActive();
  value.safety_deferred = safety_deferred;
  value.boot_completed = boot_completed_;
  value.requested_enabled = requested_enabled_;
  value.request_pending = request_pending_;
  value.lifecycle = executor_.report();
  if (!valid_) {
    value.status = OutputRuntimeLifecycleStatus::Invalid;
  } else if (safety_deferred) {
    value.status = OutputRuntimeLifecycleStatus::SafetyDeferred;
  } else if (transitionActive()) {
    value.status = OutputRuntimeLifecycleStatus::TransitionPending;
  } else if (value.mode == SupervisorMode::FaultLocked) {
    value.status = OutputRuntimeLifecycleStatus::FaultLocked;
  } else {
    value.status = OutputRuntimeLifecycleStatus::Ready;
  }
  return value;
}

bool OutputRuntimeLifecycleControl::requestEnabled(bool enabled) noexcept {
  if (!valid_ || operation_ != OutputRuntimeLifecycleOperation::None) {
    return false;
  }
  const SupervisorMode current = lifecycle_.mode();
  if (current == SupervisorMode::FaultLocked || current == SupervisorMode::MaintenanceLocked ||
      current == SupervisorMode::Recovering || current == SupervisorMode::BootLocked) {
    return false;
  }
  requested_enabled_ = enabled;
  request_pending_ = true;
  return true;
}

bool OutputRuntimeLifecycleControl::completeArming() noexcept {
  if (!arming_completion_pending_) {
    return true;
  }
  if (executor_.active()) {
    return true;
  }
  if (lifecycle_.mode() != SupervisorMode::Arming) {
    arming_completion_pending_ = false;
    return lifecycle_.mode() == SupervisorMode::Automatic;
  }
  const auto transition = lifecycle_.apply(OutputLifecycleCommand::ArmingSucceeded);
  if (transition.status != OutputLifecycleTransitionStatus::Applied &&
      transition.status != OutputLifecycleTransitionStatus::NoChange) {
    return false;
  }
  arming_completion_pending_ = false;
  return lifecycle_.mode() == SupervisorMode::Automatic;
}

bool OutputRuntimeLifecycleControl::applyPendingRequest(std::uint64_t monotonic_ms,
                                                        const ScheduleIntent& schedule) noexcept {
  if (!request_pending_ || executor_.active()) {
    return true;
  }

  if (requested_enabled_) {
    if (lifecycle_.mode() == SupervisorMode::Automatic) {
      request_pending_ = false;
      return true;
    }
    if (lifecycle_.mode() == SupervisorMode::Arming) {
      arming_completion_pending_ = true;
      request_pending_ = false;
      return true;
    }
    if (lifecycle_.mode() != SupervisorMode::Disabled) {
      return false;
    }
    const auto transition = lifecycle_.apply(OutputLifecycleCommand::EnableAutomation);
    if (transition.status != OutputLifecycleTransitionStatus::Applied &&
        transition.status != OutputLifecycleTransitionStatus::NoChange) {
      return false;
    }
    arming_completion_pending_ = lifecycle_.mode() == SupervisorMode::Arming;
    request_pending_ = false;
    return arming_completion_pending_ || lifecycle_.mode() == SupervisorMode::Automatic;
  }

  if (lifecycle_.mode() == SupervisorMode::Disabled) {
    request_pending_ = false;
    return true;
  }
  if (lifecycle_.mode() != SupervisorMode::Automatic) {
    return false;
  }

  const auto transition = lifecycle_.apply(OutputLifecycleCommand::DisableAutomation);
  if (transition.status != OutputLifecycleTransitionStatus::Applied ||
      !transition.has_policy_event ||
      transition.policy_event != OutputLifecycleEvent::AutomationOff) {
    return false;
  }
  request_pending_ = false;
  return executor_.start(transition, monotonic_ms, schedule);
}

OutputRuntimeLifecycleReport
OutputRuntimeLifecycleControl::tick(std::uint64_t monotonic_ms, const ScheduleIntent& schedule,
                                    const SafetyEnvelope& safety) noexcept {
  if (!valid_)
    return makeReport(false);

  if (operation_ == OutputRuntimeLifecycleOperation::None) {
    if (!completeArming() || !applyPendingRequest(monotonic_ms, schedule)) {
      if (lifecycle_.mode() != SupervisorMode::FaultLocked)
        (void)lifecycle_.apply(OutputLifecycleCommand::EnterFault);
      return makeReport(false);
    }
  }

  const bool deferred = executor_.active() && hardSafetyActive(safety);
  if (deferred)
    executor_.safetyDeferred(monotonic_ms);
  else if (executor_.active())
    (void)executor_.tick(monotonic_ms);
  if (operation_ != OutputRuntimeLifecycleOperation::None && !executor_.active())
    finalizeCompletedOperation();
  return makeReport(deferred);
}

OutputRuntimeLifecycleReport OutputRuntimeLifecycleControl::report() const noexcept {
  return makeReport(false);
}

} // namespace growbox::app::output
