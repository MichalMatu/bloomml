#pragma once

#include "climate/output/OutputExecution.h"

namespace growbox::app::output {

// Live authority must be supplied by the existing serialized runtime owner.
// Revisions are per endpoint (manual/auto), not a browser-supplied generation.
struct AsyncSupervisorAdmission {
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  std::uint64_t revision{};
  bool admitted{};
  bool read_only_wait{};
};

struct AsyncSupervisorContext {
  std::uint64_t configuration_generation{};
  std::uint64_t lifecycle_generation{};
  SupervisorMode mode = SupervisorMode::BootLocked;
  std::array<AsyncSupervisorAdmission, kOutputEndpointCapacity> endpoints{};
  bool safety_only{};
};

struct AsyncMaintenanceRequest {
  OutputCommand command{};
  std::uint64_t lifecycle_generation{};
  std::uint64_t deadline_ms{};
};

struct AsyncMaintenanceCompletion {
  AsyncMaintenanceRequest request{};
  TxResult result{};
  // Device-reported relay readback, not independent physical observation.
  PhysicalOutputState reported_relay = PhysicalOutputState::Unknown;
};

inline bool sameAsyncRequest(const AsyncMaintenanceRequest& a,
                             const AsyncMaintenanceRequest& b) noexcept {
  return a.lifecycle_generation == b.lifecycle_generation && a.deadline_ms == b.deadline_ms &&
         a.command.sequence == b.command.sequence && a.command.endpoint == b.command.endpoint &&
         a.command.state == b.command.state && a.command.source == b.command.source &&
         a.command.reason == b.command.reason && a.command.due_ms == b.command.due_ms;
}

// Optional maintenance-only port. All calls are bounded and nonblocking.
// start reserves work, never writes. poll is called only after current safety
// and lifecycle checks; it is the only call allowed to authorize dispatch.
// A worker must not autonomously dispatch queued writes between polls.
// cancel revokes future dispatch, but cannot undo in-flight effects.
// No concrete network implementation is admitted by this interface alone.
class AsyncMaintenanceTransport {
public:
  virtual ~AsyncMaintenanceTransport() = default;
  virtual bool handles(OutputEndpointId endpoint) const noexcept = 0;
  // Explicit immutable transport binding; does not by itself grant authority.
  virtual bool admitsCommissioning(OutputEndpointId) const noexcept {
    return false;
  }
  // Normal execution is a separately qualified composition, never implied
  // by a maintenance binding. Existing firmware keeps this false.
  virtual bool admitsSupervisor(OutputEndpointId) const noexcept {
    return false;
  }
  // Lifecycle has its own explicit admission; maintenance is never enough.
  virtual bool admitsLifecycle(OutputEndpointId) const noexcept {
    return false;
  }
  // Fresh identity/status evidence, separate from physical admission.
  virtual bool hasFreshEvidence(OutputEndpointId, std::uint64_t) const noexcept {
    return false;
  }
  virtual bool readOnlyBusy() const noexcept {
    return false;
  }
  virtual std::uint64_t transactionBudgetMs() const noexcept {
    return 5000U;
  }
  virtual bool start(const AsyncMaintenanceRequest& request) noexcept = 0;
  virtual bool poll(const AsyncMaintenanceRequest& request, std::uint64_t now_ms,
                    AsyncMaintenanceCompletion& completion) noexcept = 0;
  virtual void cancel(const AsyncMaintenanceRequest& request) noexcept = 0;
};

} // namespace growbox::app::output
