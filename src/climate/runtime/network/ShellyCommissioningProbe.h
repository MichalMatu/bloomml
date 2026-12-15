#pragma once

#include "climate/runtime/network/ShellyCommissioningConfig.h"
#include "climate/runtime/network/WifiReadinessState.h"

namespace growbox::app::climate_io::runtime {

// Explicit read-only probe on the same serialized port as maintenance.
// The caller must not run this alongside a maintenance transaction.
class ShellyCommissioningProbe final {
public:
  static constexpr std::uint64_t kProbeMs = 10000U;
  static constexpr std::uint64_t kEvidenceMs = 30000U;

  ShellyCommissioningProbe(const ShellyCommissioningConfig& config,
                           output::ShellyRpcPort& port) noexcept
      : config_(config), port_(port) {}

  bool replaceConfig(const ShellyCommissioningConfig& config) noexcept {
    if (active_ || !port_.drained() || (config.targets.count && !config.valid()))
      return false;
    revoke();
    config_ = config.targets.count ? config : ShellyCommissioningConfig{};
    return true;
  }

  bool identify(const std::array<std::uint8_t, 4U>& ip, std::uint8_t component, std::uint64_t now,
                WifiReadiness wifi, ShellyReadOnlyLocation& result) noexcept {
    result = {};
    observe(now, wifi);
    if (identity_.ipv4 == ip && identity_.channel.component == component &&
        validShellyReadOnlyLocation(identity_) && now >= identified_at_ &&
        now - identified_at_ < kEvidenceMs) {
      result = identity_;
      return true;
    }
    if (active_ || !port_.idle() || !wifi.ready || !wifi.generation ||
        now > std::numeric_limits<std::uint64_t>::max() - kProbeMs ||
        token_ == output::kShellyRpcMaxToken)
      return false;
    output::ShellyRpcRequest request{};
    request.token = ++token_;
    request.method = output::ShellyRpcMethod::GetDeviceInfo;
    request.target.component = component;
    request.discovery_ip = ip;
    if (!output::isShellyDiscovery(request))
      return false;
    identity_ = {};
    discovery_ = {ip, request.target};
    deadline_ = now + kProbeMs;
    started_ = now;
    station_ = wifi.generation;
    active_ = identifying_ = port_.dispatch(request, deadline_);
    return false;
  }

  bool start(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi) noexcept {
    observe(now, wifi);
    const auto index = find(endpoint);
    if (active_ || !port_.idle() || index == config_.targets.count || !wifi.ready ||
        wifi.generation == 0U || now > std::numeric_limits<std::uint64_t>::max() - kProbeMs ||
        token_ > output::kShellyRpcMaxToken - 2U)
      return false;
    identifying_ = false;
    index_ = index;
    evidence_[index_] = {};
    station_ = wifi.generation;
    started_ = now;
    deadline_ = now + kProbeMs;
    method_ = output::ShellyRpcMethod::GetDeviceInfo;
    active_ = submit();
    return active_;
  }

  // One explicit refresh sweeps each configured channel at most once.
  bool startPass(std::uint64_t now, WifiReadiness wifi, bool refresh = false) noexcept {
    if (active_ || !config_.valid())
      return false;
    observe(now, wifi);
    bool missing = refresh;
    for (std::size_t i = 0U; i < config_.targets.count; ++i) {
      output::ShellySwitchReadback status{};
      missing |= !read(config_.endpoints[i], now, wifi, status);
    }
    if (!missing || !start(config_.endpoints[0], now, wifi))
      return false;
    pass_ = true;
    return true;
  }

  void tick(std::uint64_t now, WifiReadiness wifi) noexcept {
    observe(now, wifi);
    if (!active_)
      return;
    if (now >= deadline_) {
      port_.cancel();
      active_ = identifying_ = false;
      pass_ = false;
      return;
    }
    output::ShellyRpcResponse response{};
    if (!port_.receive(response))
      return;
    if (identifying_) {
      active_ = identifying_ = false;
      if (response.ok && response.token == token_ &&
          response.method == output::ShellyRpcMethod::GetDeviceInfo &&
          response.observed.component == discovery_.channel.component &&
          !response.observed.actuator && output::validShellyChannel(response.observed)) {
        identity_ = {discovery_.ipv4, response.observed};
        identified_at_ = now;
      }
      return;
    }
    const auto& channel = config_.targets.locations[index_].channel;
    if (!response.ok || response.token != token_ || response.method != method_ ||
        !output::sameShellyChannel(response.observed, channel)) {
      finishChannel(now, wifi);
      return;
    }
    if (method_ == output::ShellyRpcMethod::GetDeviceInfo) {
      method_ = output::ShellyRpcMethod::GetStatus;
      active_ = submit();
      if (!active_)
        pass_ = false;
      return;
    }
    if (response.status.available && output::sameShellyChannel(response.status.channel, channel) &&
        (!response.status.has_power || std::isfinite(response.status.power_w)))
      evidence_[index_] = {station_, started_, response.status};
    finishChannel(now, wifi);
  }

  const ShellyCommissioningConfig& config() const noexcept {
    return config_;
  }

  bool active() const noexcept {
    return active_;
  }

  bool read(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
            output::ShellySwitchReadback& status) const noexcept {
    std::uint64_t observed{};
    if (active_) {
      status = {};
      return false;
    }
    return readObservation(endpoint, now, wifi, status, observed);
  }

  // Presentation only; a different channel can be sampled while this
  // observation remains fresh. Command admission still uses read().
  bool readObservation(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
                       output::ShellySwitchReadback& status,
                       std::uint64_t& observed) const noexcept {
    status = {};
    observed = 0U;
    const auto index = find(endpoint);
    if (index == config_.targets.count || !wifi.ready || wifi.generation == 0U ||
        wifi.generation != station_ || now < last_tick_)
      return false;
    const auto& item = evidence_[index];
    if (item.station != wifi.generation || !item.status.available || now < item.observed_ms ||
        now - item.observed_ms >= kEvidenceMs)
      return false;
    status = item.status;
    observed = item.observed_ms;
    return true;
  }

  // Update the relay field of already qualified evidence. A write result
  // never extends the original identity evidence lifetime.
  void recordRelay(output::OutputEndpointId endpoint, output::PhysicalOutputState relay,
                   std::uint64_t now, WifiReadiness wifi) noexcept {
    const auto index = find(endpoint);
    if (index == config_.targets.count)
      return;
    output::ShellySwitchReadback status{};
    if ((relay != output::PhysicalOutputState::On && relay != output::PhysicalOutputState::Off) ||
        !read(endpoint, now, wifi, status)) {
      evidence_[index] = {};
      return;
    }
    auto& item = evidence_[index];
    item.status.output = relay == output::PhysicalOutputState::On;
    item.status.has_power = false;
    item.status.power_w = 0.0F;
    item.status.voltage_v = {};
    item.status.current_a = {};
    item.status.energy_wh = {};
    item.status.temperature_c = {};
  }

  void revoke() noexcept {
    if (active_)
      port_.cancel();
    active_ = identifying_ = false;
    pass_ = false;
    identity_ = {};
    evidence_ = {};
    station_ = 0U;
  }

private:
  void finishChannel(std::uint64_t now, WifiReadiness wifi) noexcept {
    active_ = false;
    if (pass_ && index_ + 1U < config_.targets.count) {
      pass_ = start(config_.endpoints[index_ + 1U], now, wifi);
    } else {
      pass_ = false;
    }
  }

  void observe(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (!wifi.ready || wifi.generation == 0U || wifi.generation != station_ || now < last_tick_) {
      revoke();
      if (wifi.ready)
        station_ = wifi.generation;
    }
    last_tick_ = now;
    for (auto& item : evidence_)
      if (item.status.available &&
          (now < item.observed_ms || now - item.observed_ms >= kEvidenceMs))
        item = {};
  }

  struct Evidence {
    std::uint32_t station{};
    std::uint64_t observed_ms{};
    output::ShellySwitchReadback status{};
  };

  std::size_t find(output::OutputEndpointId endpoint) const noexcept {
    if (config_.valid())
      for (std::size_t i = 0U; i < config_.targets.count; ++i)
        if (config_.endpoints[i] == endpoint)
          return i;
    return config_.targets.count;
  }

  bool submit() noexcept {
    return port_.dispatch({++token_, method_, config_.targets.locations[index_].channel, false},
                          deadline_);
  }

  ShellyCommissioningConfig config_;
  output::ShellyRpcPort& port_;
  std::array<Evidence, ShellyReadOnlyTargets::kCapacity> evidence_{};
  std::size_t index_{};
  std::uint64_t token_{};
  std::uint64_t last_tick_{};
  std::uint64_t started_{};
  std::uint64_t deadline_{};
  std::uint32_t station_{};
  output::ShellyRpcMethod method_{};
  bool active_{};
  bool pass_{};
  bool identifying_{};
  ShellyReadOnlyLocation discovery_{}, identity_{};
  std::uint64_t identified_at_{};
};

} // namespace growbox::app::climate_io::runtime
