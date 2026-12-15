#pragma once

#include "climate/output/transport/ShellyChannelContract.h"

#include <cstdint>
#include <limits>

namespace growbox::app::output {

// A single outstanding RPC transaction. The eventual network worker owns I/O;
// this state machine never blocks or calls a network client. Only the existing
// maintenance/supervisor owner may admit a command to it.
// Conservative positive signed-32-bit wire ID range, exactly representable in JSON.
inline constexpr std::uint64_t kShellyRpcMaxToken = 2147483647U;

enum class ShellyRpcMethod : std::uint8_t { GetDeviceInfo, GetStatus, Set };
struct ShellyRpcRequest {
  std::uint64_t token{};
  ShellyRpcMethod method{};
  ShellyChannel target{};
  bool on{};
  std::array<std::uint8_t, 4U> discovery_ip{};
};
inline bool isShellyDiscovery(const ShellyRpcRequest& r) noexcept {
  const auto& ip = r.discovery_ip;
  return r.method == ShellyRpcMethod::GetDeviceInfo && !r.on && !r.target.actuator &&
         !r.target.generation && r.target.mac == std::array<std::uint8_t, 6U>{} &&
         r.target.component < 4U &&
         (ip[0] == 10U || (ip[0] == 172U && ip[1] >= 16U && ip[1] <= 31U) ||
          (ip[0] == 192U && ip[1] == 168U)) &&
         ip[3] && ip[3] != 255U;
}
struct ShellyRpcResponse {
  std::uint64_t token{};
  ShellyRpcMethod method{};
  bool ok{};
  ShellyChannel observed{};
  ShellySwitchReadback status{};
};
enum class ShellyRpcPhase : std::uint8_t {
  Idle,
  Identity,
  BeforeStatus,
  Set,
  AfterStatus,
  Completed,
  Failed,
  TimedOut
};

enum class ShellyExecutionScope : std::uint8_t { Maintenance, Supervisor };

inline bool shellySourceAllowed(ShellyExecutionScope scope, const OutputCommand& command) noexcept {
  if (scope == ShellyExecutionScope::Maintenance)
    return command.source == OutputSource::Maintenance &&
           command.reason == OutputReason::MaintenanceRequest;
  if (scope != ShellyExecutionScope::Supervisor)
    return false;
  return (command.source == OutputSource::Climate &&
          command.reason == OutputReason::ClimateDecision) ||
         (command.source == OutputSource::Schedule &&
          command.reason == OutputReason::ScheduleRequest) ||
         (command.source == OutputSource::Manual &&
          command.reason == OutputReason::ManualRequest) ||
         (command.source == OutputSource::Lifecycle &&
          (command.reason == OutputReason::LifecyclePolicy ||
           command.reason == OutputReason::FaultContainment)) ||
         (command.source == OutputSource::Safety &&
          (command.reason == OutputReason::ThermalSafety ||
           command.reason == OutputReason::FaultContainment));
}

class ShellyRpcTransaction final {
public:
  // Four request/reply pairs, each on a distinct owner poll. Allow the
  // nominal 1-second control cadence plus bounded scheduling headroom.
  static constexpr std::uint64_t kTimeoutMs = 12000U;
  ShellyRpcPhase phase() const noexcept {
    return phase_;
  }
  bool active() const noexcept {
    return phase_ == ShellyRpcPhase::Identity || phase_ == ShellyRpcPhase::BeforeStatus ||
           phase_ == ShellyRpcPhase::Set || phase_ == ShellyRpcPhase::AfterStatus;
  }
  bool writeDispatched() const noexcept {
    return write_dispatched_;
  }

  bool start(const ShellyBinding& binding, const OutputCommand& command, std::uint64_t now,
             ShellyExecutionScope scope = ShellyExecutionScope::Maintenance) noexcept {
    if (active() || !shellySourceAllowed(scope, command) ||
        admitShellyCommand(binding, binding.channel, command) != ShellyAdmission::Accepted ||
        token_ > kShellyRpcMaxToken - 4U ||
        now > std::numeric_limits<std::uint64_t>::max() - kTimeoutMs)
      return false;
    binding_ = binding;
    command_ = command;
    deadline_ = now + kTimeoutMs;
    write_dispatched_ = false;
    advance(ShellyRpcPhase::Identity);
    return true;
  }

  void tick(std::uint64_t now) noexcept {
    if (active() && now >= deadline_)
      fail(ShellyRpcPhase::TimedOut);
  }

  bool takeRequest(std::uint64_t now, ShellyRpcRequest& request) noexcept {
    tick(now);
    if (!active() || !pending_)
      return false;
    const auto method = expectedMethod();
    pending_ = false;
    if (method == ShellyRpcMethod::Set)
      write_dispatched_ = true;
    request = {token_, method, binding_.channel, command_.state == BinaryOutputState::On};
    return true;
  }

  bool accept(const ShellyRpcResponse& response, std::uint64_t now) noexcept {
    tick(now);
    if (!active() || pending_ || response.token != token_ || response.method != expectedMethod())
      return false;
    if (!response.ok || !validShellyChannel(response.observed) ||
        !sameShellyChannel(binding_.channel, response.observed)) {
      fail(ShellyRpcPhase::Failed);
      return true;
    }
    switch (phase_) {
    case ShellyRpcPhase::Identity:
      advance(ShellyRpcPhase::BeforeStatus);
      break;
    case ShellyRpcPhase::BeforeStatus:
      if (!validStatus(response.status)) {
        fail(ShellyRpcPhase::Failed);
      } else {
        advance(ShellyRpcPhase::Set);
      }
      break;
    case ShellyRpcPhase::Set:
      // RPC acknowledgement is insufficient, even if it reports was_on.
      advance(ShellyRpcPhase::AfterStatus);
      break;
    case ShellyRpcPhase::AfterStatus:
      if (verifyShellyReadback(binding_, command_, response.status) == ShellyAdmission::Accepted)
        fail(ShellyRpcPhase::Completed);
      else
        fail(ShellyRpcPhase::Failed);
      break;
    default:
      return false;
    }
    return true;
  }

  // Cancellation cannot undo an already dispatched write. Never retry
  // automatically; only an explicit new, independently authorized request.
  void cancel() noexcept {
    if (active())
      fail(ShellyRpcPhase::Failed);
  }

private:
  bool validStatus(const ShellySwitchReadback& status) const noexcept {
    return status.available && validShellyChannel(status.channel) &&
           sameShellyChannel(binding_.channel, status.channel) &&
           (!status.has_power || std::isfinite(status.power_w));
  }
  ShellyRpcMethod expectedMethod() const noexcept {
    if (phase_ == ShellyRpcPhase::Identity)
      return ShellyRpcMethod::GetDeviceInfo;
    if (phase_ == ShellyRpcPhase::Set)
      return ShellyRpcMethod::Set;
    return ShellyRpcMethod::GetStatus;
  }
  void advance(ShellyRpcPhase phase) noexcept {
    phase_ = phase;
    ++token_;
    pending_ = true;
  }
  void fail(ShellyRpcPhase phase) noexcept {
    phase_ = phase;
    pending_ = false;
  }

  ShellyBinding binding_{};
  OutputCommand command_{};
  std::uint64_t deadline_{};
  std::uint64_t token_{};
  ShellyRpcPhase phase_{ShellyRpcPhase::Idle};
  bool pending_{false};
  bool write_dispatched_{false};
};

} // namespace growbox::app::output
