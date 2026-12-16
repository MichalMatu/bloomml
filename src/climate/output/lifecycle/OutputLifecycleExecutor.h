#pragma once

#include "climate/output/OutputTransport.h"
#include "climate/output/lifecycle/OutputSupervisorLifecycle.h"
#include "climate/output/supervisor/OutputSupervisorResolver.h"
#include "climate/output/transport/AsyncMaintenanceTransport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace growbox::app::output {

inline bool hardSafetyActive(const SafetyEnvelope& safety) noexcept {
  for (const auto& constraint : safety.endpoints) {
    if (!safetyConstraintActive(constraint)) {
      continue;
    }
    if (constraint.constraint == SafetyConstraint::ForceOff ||
        constraint.constraint == SafetyConstraint::ForceOn ||
        constraint.constraint == SafetyConstraint::Inhibit) {
      return true;
    }
  }
  return false;
}

enum class OutputLifecycleExecutionStatus : std::uint8_t {
  Idle = 0U,
  Pending,
  Completed,
  CompletedWithFailures,
  FaultLocked,
  InvalidConfiguration,
  InvalidTransition,
  InvalidPlan,
  Busy,
};

struct OutputLifecycleExecutionReport {
  OutputLifecycleExecutionStatus status = OutputLifecycleExecutionStatus::Idle;
  bool active = false;
  bool containment_active = false;
  OutputLifecycleEvent event = OutputLifecycleEvent::Boot;
  std::uint8_t next_order = 0U;
  std::uint8_t terminal_failures = 0U;
  std::uint8_t current_attempts = 0U;
  bool has_last_result = false;
  ExecutionStepResult last_result{};
  bool async_pending{};
  OutputEndpointId async_endpoint = kInvalidOutputEndpoint;
};

class OutputLifecycleExecutor final {
public:
  OutputLifecycleExecutor(const OutputPolicyConfig& policy, OutputSupervisorLifecycle& lifecycle,
                          OutputTransport& transport, OutputStateStore& state_store,
                          OutputSupervisorResolverConfig resolver_config,
                          AsyncMaintenanceTransport* asynchronous = nullptr) noexcept;

  bool valid() const noexcept {
    return valid_;
  }
  bool quarantined(OutputEndpointId endpoint) const noexcept;
  bool active() const noexcept {
    return active_;
  }
  bool canReconfigure() const noexcept {
    return !active_ && !async_pending_ &&
           std::none_of(async_quarantine_.begin(), async_quarantine_.end(),
                        [](bool v) { return v; });
  }
  bool reconfigure(const OutputPolicyConfig& policy,
                   OutputSupervisorResolverConfig config) noexcept {
    if (!canReconfigure() || lifecycle_.mode() != SupervisorMode::BootLocked ||
        validateOutputPolicyConfig(policy) != OutputPolicyConfigStatus::Ok ||
        config.count != policy.count)
      return false;
    policy_ = policy;
    resolver_config_ = config;
    clearPlan();
    containment_active_ = false;
    schedule_snapshot_ = {};
    plan_generation_ = 0U;
    async_reader_ = nullptr;
    async_reader_context_ = nullptr;
    async_context_set_ = false;
    async_context_ = {};
    async_request_ = {};
    valid_ = validateComposition();
    status_ = valid_ ? OutputLifecycleExecutionStatus::Idle
                     : OutputLifecycleExecutionStatus::InvalidConfiguration;
    return valid_;
  }
  OutputLifecycleExecutionStatus status() const noexcept {
    return status_;
  }
  void setEndpointEligibility(const OutputEndpointEligibility& eligibility) noexcept {
    eligibility_ = eligibility;
  }

  bool start(const OutputLifecycleTransitionReport& transition, std::uint64_t monotonic_ms,
             const ScheduleIntent& schedule) noexcept;
  bool start(const OutputLifecycleTransitionReport& transition,
             std::uint64_t monotonic_ms) noexcept {
    return start(transition, monotonic_ms, ScheduleIntent{});
  }

  // Fresh, owner-supplied snapshot for this exact tick only. No HTTP-supplied authority.
  void setAsyncContext(const AsyncSupervisorContext& live, std::uint64_t now) noexcept {
    async_context_ = live;
    async_context_ms_ = now;
    async_context_set_ = true;
  }
  using AsyncContextReader = AsyncSupervisorContext (*)(const void*, std::uint64_t) noexcept;
  // Existing serialized runtime calls this for its tick, including transitions
  // that change the lifecycle generation inside automation control.
  void setAsyncContextReader(AsyncContextReader read, const void* context) noexcept {
    async_reader_ = read;
    async_reader_context_ = context;
    if (!read)
      async_context_set_ = false;
  }
  void safetyDeferred(std::uint64_t now) noexcept;
  OutputLifecycleExecutionReport tick(std::uint64_t monotonic_ms) noexcept;
  // Abort a pending lifecycle plan without fabricating a transport result. This is
  // used only when a higher-priority fault transition supersedes the old plan.
  bool cancelPending(std::uint64_t now = 0U) noexcept;
  OutputLifecycleExecutionReport report() const noexcept;

private:
  struct PendingStep {
    bool present = false;
    OutputLifecycleActionPolicy policy{};
    OutputCommand command{};
    std::uint8_t attempts = 0U;
  };

  bool validateComposition() const noexcept;
  const OutputSupervisorEndpointBinding* findBinding(OutputEndpointId endpoint) const noexcept;
  static bool timeReached(std::uint64_t now, std::uint64_t due) noexcept;
  static bool scheduleState(const ScheduleIntent& schedule, OutputEndpointId endpoint,
                            BinaryOutputState& state) noexcept;
  bool buildPlan(OutputLifecycleEvent event, std::uint64_t monotonic_ms,
                 const ScheduleIntent& schedule) noexcept;
  bool buildStep(const OutputEndpointPolicy& endpoint, OutputLifecycleEvent event,
                 std::uint64_t monotonic_ms, const ScheduleIntent& schedule,
                 PendingStep& step) noexcept;
  bool commandAlreadyCompleted(const OutputCommand& command) const noexcept;
  void synchronizeBinary(const OutputCommand& command, std::uint64_t monotonic_ms) noexcept;
  const AsyncSupervisorAdmission* asyncAdmission(OutputEndpointId endpoint,
                                                 std::uint64_t now) const noexcept;
  void quarantine(const OutputCommand& command, std::uint64_t now, bool uncertain) noexcept;
  void cancelAsync(std::uint64_t now) noexcept;
  void failAsyncStep(std::uint64_t now) noexcept;
  void serviceAsync(PendingStep& step, std::uint64_t now) noexcept;
  void advanceStep() noexcept;
  std::uint64_t nextSequence() noexcept;
  void clearPlan() noexcept;
  void finishPlan() noexcept;
  bool beginFaultContainment(std::uint64_t monotonic_ms) noexcept;
  void failClosed(OutputLifecycleExecutionStatus status) noexcept;

  OutputPolicyConfig policy_{};
  OutputEndpointEligibility eligibility_{};
  OutputSupervisorLifecycle& lifecycle_;
  OutputTransport& transport_;
  OutputStateStore& state_store_;
  OutputSupervisorResolverConfig resolver_config_{};
  std::array<PendingStep, kOutputEndpointCapacity> steps_{};
  ScheduleIntent schedule_snapshot_{};
  OutputLifecycleEvent event_{OutputLifecycleEvent::Boot};
  OutputLifecycleExecutionStatus status_{OutputLifecycleExecutionStatus::Idle};
  std::uint8_t cursor_{0U};
  std::uint8_t terminal_failures_{0U};
  std::uint64_t sequence_{0U};
  std::uint64_t plan_generation_{0U};
  bool active_{false};
  bool containment_active_{false};
  bool valid_{false};
  bool has_last_result_{false};
  ExecutionStepResult last_result_{};
  AsyncMaintenanceTransport* asynchronous_{};
  AsyncContextReader async_reader_{};
  const void* async_reader_context_{};
  AsyncSupervisorContext async_context_{};
  std::uint64_t async_context_ms_{};
  bool async_context_set_{};
  AsyncMaintenanceRequest async_request_{};
  std::uint64_t async_config_generation_{};
  std::uint64_t async_revision_{};
  std::uint64_t async_last_poll_ms_{};
  bool async_pending_{};
  bool read_waiting_{};
  std::uint64_t read_wait_started_{};
  std::array<bool, kOutputEndpointCapacity> async_quarantine_{};
};

} // namespace growbox::app::output
