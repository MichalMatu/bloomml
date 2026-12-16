#pragma once

#include "climate/output/lifecycle/OutputLifecycleExecutor.h"

#include <cstdint>

namespace growbox::app::output {

enum class OutputRuntimeLifecycleOperation : std::uint8_t {
  None = 0U,
  Boot,
  Fault,
};

enum class OutputRuntimeLifecycleStatus : std::uint8_t {
  Ready = 0U,
  TransitionPending,
  SafetyDeferred,
  FaultLocked,
  Invalid,
};

struct OutputRuntimeLifecycleReport {
  OutputRuntimeLifecycleStatus status = OutputRuntimeLifecycleStatus::Ready;
  SupervisorMode mode = SupervisorMode::BootLocked;
  OutputRuntimeLifecycleOperation operation = OutputRuntimeLifecycleOperation::None;
  bool active = false;
  bool safety_deferred = false;
  bool boot_completed = false;
  bool requested_enabled = false;
  bool request_pending = false;
  OutputLifecycleExecutionReport lifecycle{};
};

class OutputRuntimeLifecycleControl final {
public:
  OutputRuntimeLifecycleControl(OutputSupervisorLifecycle& lifecycle,
                                OutputLifecycleExecutor& executor) noexcept;

  bool valid() const noexcept {
    return valid_;
  }
  bool transitionActive() const noexcept {
    return operation_ != OutputRuntimeLifecycleOperation::None || executor_.active() ||
           request_pending_ || arming_completion_pending_;
  }
  bool reconfigure() noexcept {
    if (transitionActive() || executor_.active() || lifecycle_.mode() != SupervisorMode::BootLocked)
      return false;
    boot_completed_ = requested_enabled_ = request_pending_ = arming_completion_pending_ = false;
    valid_ = lifecycle_.valid() && executor_.valid();
    return valid_;
  }
  bool bootCompleted() const noexcept {
    return boot_completed_;
  }
  OutputRuntimeLifecycleOperation operation() const noexcept {
    return operation_;
  }

  bool requestedEnabled() const noexcept {
    return requested_enabled_;
  }
  bool requestPending() const noexcept {
    return request_pending_;
  }
  SupervisorMode mode() const noexcept {
    return lifecycle_.mode();
  }
  bool requestEnabled(bool enabled) noexcept;

  bool beginBoot(std::uint64_t monotonic_ms, const ScheduleIntent& schedule) noexcept;
  bool requestFault(std::uint64_t monotonic_ms, const ScheduleIntent& schedule) noexcept;

  OutputRuntimeLifecycleReport tick(std::uint64_t monotonic_ms, const ScheduleIntent& schedule,
                                    const SafetyEnvelope& safety) noexcept;
  OutputRuntimeLifecycleReport report() const noexcept;

private:
  bool start(OutputLifecycleCommand command, OutputRuntimeLifecycleOperation operation,
             std::uint64_t monotonic_ms, const ScheduleIntent& schedule) noexcept;
  void finalizeCompletedOperation() noexcept;
  bool completeArming() noexcept;
  bool applyPendingRequest(std::uint64_t monotonic_ms, const ScheduleIntent& schedule) noexcept;
  OutputRuntimeLifecycleReport makeReport(bool safety_deferred) const noexcept;

  OutputSupervisorLifecycle& lifecycle_;
  OutputLifecycleExecutor& executor_;
  OutputRuntimeLifecycleOperation operation_{OutputRuntimeLifecycleOperation::None};
  bool boot_completed_{false};
  bool requested_enabled_{false};
  bool request_pending_{false};
  bool arming_completion_pending_{false};
  bool valid_{false};
};

} // namespace growbox::app::output
