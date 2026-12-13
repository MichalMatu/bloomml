#pragma once

#include "climate/output/OutputTransport.h"
#include "climate/output/supervisor/OutputSupervisorResolver.h"
#include "climate/output/transport/AsyncMaintenanceTransport.h"

#include <cstdint>

namespace growbox::app::output {

// Live authority must be supplied by the existing serialized runtime owner.
// Revisions are per endpoint (manual/auto), not a browser-supplied generation.
struct AsyncSupervisorAdmission {
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  std::uint64_t revision{};
  bool admitted{};
};

struct AsyncSupervisorContext {
  std::uint64_t configuration_generation{};
  std::uint64_t lifecycle_generation{};
  SupervisorMode mode = SupervisorMode::BootLocked;
  std::array<AsyncSupervisorAdmission, kOutputEndpointCapacity> endpoints{};
};

enum class AsyncSupervisorStatus : std::uint8_t {
  Idle,
  Pending,
  Completed,
  CancelledUncertain,
  FaultLocked,
  NotAdmitted
};

struct AsyncSupervisorEvent {
  AsyncSupervisorStatus status = AsyncSupervisorStatus::Idle;
  OutputCommand command{};
  PhysicalOutputState reported_relay = PhysicalOutputState::Unknown;
};

class OutputSupervisorExecutor final {
public:
  OutputSupervisorExecutor(OutputTransport& transport, OutputStateStore& state_store,
                           OutputSupervisorResolverConfig config,
                           AsyncMaintenanceTransport* asynchronous = nullptr) noexcept;

  bool valid() const noexcept {
    return valid_;
  }

  // A transport failure is represented in ExecutionReport and does not make
  // this method fail. false is reserved for invalid supervisor contracts or
  // internal bookkeeping failures.
  bool execute(const OutputSupervisorResolution& resolution, std::uint64_t attempted_ms,
               ExecutionReport& report) noexcept;

  // One existing supervisor, one single-flight transport reservation.
  // Terminal async evidence is separate from the synchronous per-cycle report;
  // Pending is never a successful command or a physical observation.
  bool executeMixed(const OutputSupervisorResolution& resolution, std::uint64_t now_ms,
                    const AsyncSupervisorContext& live, ExecutionReport& synchronous,
                    AsyncSupervisorEvent& asynchronous) noexcept;
  bool hasAsyncTransport() const noexcept {
    return asynchronous_ != nullptr;
  }
  bool handlesAsync(OutputEndpointId endpoint) const noexcept {
    return asynchronous_ && asynchronous_->handles(endpoint);
  }
  bool asyncPending() const noexcept {
    return pending_.active;
  }
  bool asyncFaulted() const noexcept {
    return async_faulted_;
  }
  // Existing lifecycle owner calls before reconfiguration/lock. A cancelled
  // in-flight write is uncertain. No retry or unlock is provided here.
  AsyncSupervisorEvent cancelPending(std::uint64_t now_ms) noexcept;

private:
  struct Pending {
    AsyncMaintenanceRequest request{};
    BinaryActuatorProposal proposal{};
    std::uint64_t configuration_generation{};
    std::uint64_t revision{};
    std::uint64_t last_poll_ms{};
    bool has_policy{};
    bool active{};
  };
  bool executeSync(const OutputSupervisorResolution& resolution, std::uint64_t attempted_ms,
                   ExecutionReport& report) noexcept;
  const AsyncSupervisorAdmission* admission(const AsyncSupervisorContext& live,
                                            OutputEndpointId endpoint) const noexcept;
  bool current(const OutputSupervisorResolution& resolution, const AsyncSupervisorContext& live,
               std::uint64_t now_ms) const noexcept;
  AsyncSupervisorEvent failPending(std::uint64_t now_ms, bool same_owner) noexcept;
  AsyncSupervisorEvent advanceAsync(const OutputSupervisorResolution& resolution,
                                    const AsyncSupervisorContext& live,
                                    std::uint64_t now_ms) noexcept;

  static bool validConfig(const OutputSupervisorResolverConfig& config) noexcept;
  const OutputSupervisorEndpointBinding* findBinding(OutputEndpointId endpoint) const noexcept;
  static const OutputSupervisorEndpointResolution*
  findResolution(const OutputSupervisorResolution& resolution, OutputEndpointId endpoint) noexcept;
  bool validateResolution(const OutputSupervisorResolution& resolution) const noexcept;

  OutputTransport& transport_;
  OutputStateStore& state_store_;
  OutputSupervisorResolverConfig config_{};
  bool valid_{false};
  AsyncMaintenanceTransport* asynchronous_{};
  Pending pending_{};
  bool async_faulted_{};
};

} // namespace growbox::app::output
