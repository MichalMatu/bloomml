#pragma once

#include "climate/runtime/network/ShellyReadOnlyProbe.h"
#include "climate/runtime/network/WifiReadinessState.h"

namespace growbox::app::climate_io::runtime {

// One explicit diagnostic pass at a time; no discovery or physical authority.
// One firmware-lifetime worker owns the entire currently bound allowlist.
// The caller may explicitly restart only after the previous worker is drained.
template <class Worker> class ShellyDiagnosticPass final {
public:
  struct ChannelResult {
    ShellyProbeState state = ShellyProbeState::Idle;
    ShellyProbeDiagnostic diagnostic{};
    output::ShellySwitchReadback status{};
    std::uint64_t observed_ms = 0U;
  };

  explicit ShellyDiagnosticPass(ShellyReadOnlyTargets targets) noexcept
      : targets_(targets), worker_(targets) {}

  void cancelForRebind() noexcept {
    if (active_)
      worker_.cancel();
    active_ = false;
    results_ = {};
  }

  bool replaceTargets(const ShellyReadOnlyTargets& targets) noexcept {
    if (active_ || !worker_.idle() || (targets.count && !targets.valid()) ||
        !worker_.replaceTargets(targets))
      return false;
    targets_ = targets.count ? targets : ShellyReadOnlyTargets{};
    results_ = {};
    return true;
  }

  bool start(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (started_ || !targets_.valid() || !wifi.ready || wifi.generation == 0U ||
        now > std::numeric_limits<std::uint64_t>::max() - kDeadlineMs)
      return false;
    started_ = true;
    station_generation_ = wifi.generation;
    last_tick_ = now;
    worker_started_ = worker_.begin();
    if (!worker_started_) {
      results_[0].state = ShellyProbeState::Failed;
      results_[0].diagnostic = {ShellyProbeFailure::WorkerStart, ShellyProbeState::Idle, {}};
      return false;
    }
    return beginPass(now, wifi);
  }

  // Never create another worker, reuse a token, or accept an outstanding reply.
  bool restart(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (!started_ || !worker_started_ || !targets_.valid() || active_ || !worker_.idle() ||
        !wifi.ready || wifi.generation == 0U || now < last_tick_ ||
        now > std::numeric_limits<std::uint64_t>::max() - kDeadlineMs ||
        token_ > output::kShellyRpcMaxToken - targets_.count * 2U)
      return false;
    return beginPass(now, wifi);
  }

  void tick(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (!started_)
      return;
    if (!wifi.ready || wifi.generation != station_generation_ || now < last_tick_) {
      invalidate(now < last_tick_ ? ShellyProbeFailure::ClockRegression
                                  : ShellyProbeFailure::Disconnected);
    } else {
      last_tick_ = now;
      for (auto& result : results_) {
        if (result.state == ShellyProbeState::Completed &&
            now - result.observed_ms >= kDeadlineMs) {
          expire(result, ShellyProbeFailure::Stale);
        }
      }
    }
    output::ShellyRpcResponse reply{};
    ShellyReadOnlyDiagnostic diagnostic{};
    if (!active_) {
      if (!worker_.idle())
        (void)worker_.poll(reply, &diagnostic);
      return;
    }
    if (now >= deadline_) {
      worker_.cancel();
      fail(ShellyProbeFailure::Deadline, {});
      active_ = false;
      return;
    }
    if (!worker_.poll(reply, &diagnostic))
      return;
    auto& result = results_[index_];
    const auto method = expectedMethod();
    if (diagnostic.completion != ShellyReadOnlyCompletion::Completed || !reply.ok) {
      fail(ShellyProbeFailure::WorkerReply, diagnostic);
    } else if (reply.token != token_ || reply.method != method ||
               !output::sameShellyChannel(reply.observed, targets_.locations[index_].channel)) {
      fail(ShellyProbeFailure::InvalidReply, {});
    } else if (method == output::ShellyRpcMethod::GetDeviceInfo) {
      result.state = ShellyProbeState::Channel;
      if (!submit(output::ShellyRpcMethod::GetStatus)) {
        fail(ShellyProbeFailure::Submit, {});
        active_ = false;
      }
      return;
    } else if (!reply.status.available ||
               !output::sameShellyChannel(reply.status.channel,
                                          targets_.locations[index_].channel) ||
               (reply.status.has_power && !std::isfinite(reply.status.power_w))) {
      fail(ShellyProbeFailure::InvalidReply, {});
    } else {
      result.state = ShellyProbeState::Completed;
      result.status = reply.status;
      // Use request admission time as conservative lower bound on observation.
      result.observed_ms = channel_started_;
    }
    ++index_;
    if (index_ == targets_.count)
      active_ = false;
    else
      beginChannel(now);
  }

  bool active() const noexcept {
    return active_;
  }

  // Single-owner read; never expose a pointer to live storage. The caller
  // supplies the current clock and Wi-Fi generation, not a cached admission.
  bool readResult(std::size_t index, std::uint64_t now, WifiReadiness wifi,
                  ChannelResult& result) const noexcept {
    result = {};
    if (index >= targets_.count || index >= results_.size())
      return false;
    result = results_[index];
    if (result.state != ShellyProbeState::Completed)
      return true;
    if (now < last_tick_ || now < result.observed_ms) {
      expire(result, ShellyProbeFailure::ClockRegression);
    } else if (!wifi.ready || wifi.generation != station_generation_) {
      expire(result, ShellyProbeFailure::Disconnected);
    } else if (now - result.observed_ms >= kDeadlineMs) {
      expire(result, ShellyProbeFailure::Stale);
    }
    return true;
  }

private:
  static constexpr std::uint64_t kDeadlineMs = 10000U;

  bool beginPass(std::uint64_t now, WifiReadiness wifi) noexcept {
    results_ = {};
    index_ = 0U;
    station_generation_ = wifi.generation;
    last_tick_ = now;
    active_ = true;
    beginChannel(now);
    return active_;
  }

  static void expire(ChannelResult& result, ShellyProbeFailure reason) noexcept {
    result.state = ShellyProbeState::Expired;
    result.status = {};
    result.diagnostic = {reason, ShellyProbeState::Completed, {}};
  }

  output::ShellyRpcMethod expectedMethod() const noexcept {
    return results_[index_].state == ShellyProbeState::Identity
               ? output::ShellyRpcMethod::GetDeviceInfo
               : output::ShellyRpcMethod::GetStatus;
  }

  bool submit(output::ShellyRpcMethod method) noexcept {
    return worker_.submit({++token_, method, targets_.locations[index_].channel, false}, deadline_);
  }

  void beginChannel(std::uint64_t now) noexcept {
    results_[index_].state = ShellyProbeState::Identity;
    if (now > std::numeric_limits<std::uint64_t>::max() - kDeadlineMs) {
      fail(ShellyProbeFailure::Deadline, {});
      active_ = false;
      return;
    }
    channel_started_ = now;
    deadline_ = now + kDeadlineMs;
    if (!submit(output::ShellyRpcMethod::GetDeviceInfo)) {
      fail(ShellyProbeFailure::Submit, {});
      active_ = false;
    }
  }

  void fail(ShellyProbeFailure reason, ShellyReadOnlyDiagnostic diagnostic) noexcept {
    auto& result = results_[index_];
    result.diagnostic = {reason, result.state, diagnostic};
    result.state = ShellyProbeState::Failed;
    result.status = {};
  }

  void invalidate(ShellyProbeFailure reason) noexcept {
    if (active_) {
      worker_.cancel();
      fail(reason, {});
      active_ = false;
    }
    for (auto& result : results_) {
      if (result.state == ShellyProbeState::Completed) {
        expire(result, reason);
      }
    }
  }

  ShellyReadOnlyTargets targets_;
  Worker worker_;
  std::array<ChannelResult, ShellyReadOnlyTargets::kCapacity> results_{};
  bool started_ = false;
  bool worker_started_ = false;
  bool active_ = false;
  std::size_t index_ = 0U;
  std::uint32_t station_generation_ = 0U;
  std::uint64_t token_ = 0U;
  std::uint64_t last_tick_ = 0U;
  std::uint64_t channel_started_ = 0U;
  std::uint64_t deadline_ = 0U;
};

} // namespace growbox::app::climate_io::runtime
