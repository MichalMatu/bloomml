#pragma once

#include "climate/runtime/network/RuntimeWifiProvisioning.h"
#include "climate/runtime/network/ShellyReadOnlyMailbox.h"
#include <cstring>
#include <limits>
#include <optional>

namespace growbox::app::climate_io::runtime {

// Explicit target supplied locally. No discovery, DNS, persisted addresses,
// write authority or arbitrary RPC. Format: 8 hex IPv4, 12 hex MAC, gen, id.
inline bool parseShellyProbeLocation(const char* args, ShellyReadOnlyLocation& location) noexcept {
  location = {};
  if (!args || std::strlen(args) != 25U || args[8] != ' ' || args[21] != ' ' || args[23] != ' ' ||
      (args[22] != '3' && args[22] != '4') || args[24] < '0' || args[24] > '3')
    return false;
  auto decode = [](const char* text, auto& bytes) {
    for (std::size_t i = 0; i < bytes.size(); ++i) {
      const auto hi = provisioningHex(text[2U * i]);
      const auto lo = provisioningHex(text[2U * i + 1U]);
      if (hi < 0 || lo < 0)
        return false;
      bytes[i] = static_cast<std::uint8_t>(hi * 16 + lo);
    }
    return true;
  };
  if (!decode(args, location.ipv4) || !decode(args + 9, location.channel.mac))
    return false;
  location.channel.generation = static_cast<std::uint8_t>(args[22] - '0');
  location.channel.component = static_cast<std::uint8_t>(args[24] - '0');
  return validShellyReadOnlyLocation(location) &&
         (location.channel.generation != 3U || location.channel.component == 0U);
}

enum class ShellyProbeState { Idle, Identity, Channel, Completed, Failed, Expired };
enum class ShellyProbeFailure : std::uint8_t {
  None,
  WorkerStart,
  Submit,
  Disconnected,
  Deadline,
  ClockRegression,
  WorkerReply,
  InvalidReply,
  Stale
};

struct ShellyProbeDiagnostic {
  ShellyProbeFailure failure = ShellyProbeFailure::None;
  ShellyProbeState phase = ShellyProbeState::Idle;
  ShellyReadOnlyDiagnostic worker{};
};

// Single selected channel per boot. Worker ownership is firmware-long.
// All HTTP requests remain strictly read-only; results are diagnostic only.
template <class Worker> class ShellyReadOnlyProbe final {
public:
  bool start(const ShellyReadOnlyLocation& location, std::uint64_t now, bool connected) noexcept {
    if (!connected || state_ != ShellyProbeState::Idle || location.channel.actuator ||
        !validShellyReadOnlyLocation(location) ||
        (location.channel.generation == 3U && location.channel.component != 0U) ||
        now > std::numeric_limits<std::uint64_t>::max() - 10000U)
      return false;
    location_ = location;
    last_tick_ = now;
    deadline_ = now + 10000U;
    worker_.emplace(location_);
    state_ = ShellyProbeState::Identity;
    if (!worker_->begin()) {
      fail(ShellyProbeFailure::WorkerStart);
      return false;
    }
    if (!worker_->submit(request(1U, output::ShellyRpcMethod::GetDeviceInfo), deadline_)) {
      fail(ShellyProbeFailure::Submit);
      return false;
    }
    return true;
  }

  void tick(std::uint64_t now, bool connected) noexcept {
    if (!worker_)
      return;
    if (state_ == ShellyProbeState::Completed &&
        (!connected || now < completed_ || now - completed_ >= 10000U)) {
      diagnostic_ = {!connected ? ShellyProbeFailure::Disconnected
                                : (now < completed_ ? ShellyProbeFailure::ClockRegression
                                                    : ShellyProbeFailure::Stale),
                     state_,
                     {}};
      state_ = ShellyProbeState::Expired;
      status_ = {};
    }
    if (!active()) {
      // Drain any late result without granting authority or allowing retry.
      output::ShellyRpcResponse discarded{};
      (void)worker_->poll(discarded);
      return;
    }
    if (!connected || now < last_tick_ || now >= deadline_) {
      worker_->cancel();
      fail(!connected ? ShellyProbeFailure::Disconnected
                      : (now < last_tick_ ? ShellyProbeFailure::ClockRegression
                                          : ShellyProbeFailure::Deadline));
      return;
    }
    last_tick_ = now;
    output::ShellyRpcResponse reply{};
    ShellyReadOnlyDiagnostic worker_diagnostic{};
    if (!worker_->poll(reply, &worker_diagnostic))
      return;
    if (!reply.ok || worker_diagnostic.completion != ShellyReadOnlyCompletion::Completed) {
      fail(ShellyProbeFailure::WorkerReply, worker_diagnostic);
      return;
    }
    const bool identity = state_ == ShellyProbeState::Identity;
    if (reply.token != (identity ? 1U : 2U) ||
        reply.method != (identity ? output::ShellyRpcMethod::GetDeviceInfo
                                  : output::ShellyRpcMethod::GetStatus) ||
        !output::sameShellyChannel(location_.channel, reply.observed)) {
      fail(ShellyProbeFailure::InvalidReply);
      return;
    }
    if (identity) {
      state_ = ShellyProbeState::Channel;
      if (!worker_->submit(request(2U, output::ShellyRpcMethod::GetStatus), deadline_))
        fail(ShellyProbeFailure::Submit);
      return;
    }
    if (!reply.status.available ||
        !output::sameShellyChannel(location_.channel, reply.status.channel) ||
        (reply.status.has_power && !std::isfinite(reply.status.power_w))) {
      fail(ShellyProbeFailure::InvalidReply);
      return;
    }
    status_ = reply.status;
    completed_ = now;
    state_ = ShellyProbeState::Completed;
  }

  ShellyProbeState state() const noexcept {
    return state_;
  }
  const output::ShellySwitchReadback& status() const noexcept {
    return status_;
  }
  const ShellyProbeDiagnostic& diagnostic() const noexcept {
    return diagnostic_;
  }
  const char* stateName() const noexcept {
    switch (state_) {
    case ShellyProbeState::Idle:
      return "idle";
    case ShellyProbeState::Identity:
      return "identity";
    case ShellyProbeState::Channel:
      return "channel";
    case ShellyProbeState::Completed:
      return "completed";
    case ShellyProbeState::Failed:
      return "failed";
    case ShellyProbeState::Expired:
      return "expired";
    }
    return "unknown";
  }

private:
  void fail(ShellyProbeFailure failure, ShellyReadOnlyDiagnostic worker = {}) noexcept {
    diagnostic_ = {failure, state_, worker};
    status_ = {};
    state_ = ShellyProbeState::Failed;
  }
  bool active() const noexcept {
    return state_ == ShellyProbeState::Identity || state_ == ShellyProbeState::Channel;
  }
  output::ShellyRpcRequest request(std::uint64_t token,
                                   output::ShellyRpcMethod method) const noexcept {
    return {token, method, location_.channel, false};
  }
  std::optional<Worker> worker_;
  ShellyReadOnlyLocation location_{};
  ShellyProbeState state_{ShellyProbeState::Idle};
  std::uint64_t last_tick_{};
  std::uint64_t deadline_{};
  ShellyProbeDiagnostic diagnostic_{};
  std::uint64_t completed_{};
  output::ShellySwitchReadback status_{};
};

} // namespace growbox::app::climate_io::runtime
