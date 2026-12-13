#pragma once

#include "climate/runtime/admin/ShellyMeterSnapshot.h"
#include "climate/runtime/network/ShellyReadOnlyWorker.h"
#include <esp_log.h>

namespace growbox::app::climate_io::runtime {

// One firmware-lifetime worker, one identity probe and one RPC adapter for
// both presentation and future normal supervisor commands. Observation-only
// UART requests cannot grant actuation or replace an active output binding.
class LocalShellyDiagnostic final {
public:
  explicit LocalShellyDiagnostic(ShellyReadOnlyTargets targets) noexcept
      : owner_(observationConfig(targets), output::ShellyExecutionScope::Supervisor),
        meters_(owner_.config().targets) {}

  const admin::ShellyMeterSnapshot& meters() const noexcept {
    return meters_;
  }
  output::AsyncMaintenanceTransport& transport() noexcept {
    return owner_.runtimeTransport();
  }
  const ShellyCommissioningConfig& configuration() const noexcept {
    return owner_.config();
  }
  bool drained() const noexcept {
    return !rebind_pending_ && owner_.drained();
  }
  bool explicitlyObserved() const noexcept {
    return explicitly_observed_;
  }
  bool readObservation(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
                       output::ShellySwitchReadback& status,
                       std::uint64_t& observed_ms) const noexcept {
    return owner_.readObservation(endpoint, now, wifi, status, observed_ms);
  }
  bool started() const noexcept {
    return started_;
  }

  // Existing local physical service observation command is meter-only.
  // Never downgrade/erase a configured actuator through the diagnostic path.
  bool requestTargets(const ShellyReadOnlyTargets& targets) noexcept {
    if (rebind_pending_ || (targets.count && !targets.valid()))
      return false;
    for (std::size_t i = 0U; i < targets.count; ++i)
      if (targets.locations[i].channel.actuator)
        return false;
    for (std::size_t i = 0U; i < owner_.config().targets.count; ++i)
      if (owner_.config().targets.locations[i].channel.actuator)
        return false;
    if (owner_.commandActive())
      return false;
    pending_ = observationConfig(targets);
    rebind_pending_ = true;
    owner_.revokeProbe();
    (void)meters_.replaceBindings({});
    return true;
  }

  // Activation owner only after its complete lifecycle/transport quiescence.
  // The configuration is the projection of the ONE configured equipment
  // registry, not a second registry; this method grants no output authority.
  bool replaceConfiguration(const ShellyCommissioningConfig& candidate) noexcept {
    if (!drained() || (candidate.targets.count && !candidate.valid()) || !owner_.rebind(candidate))
      return false;
    (void)meters_.replaceBindings(candidate.targets);
    last_attempt_ = 0U;
    return true;
  }

  void tick(std::uint64_t now, WifiReadiness wifi, bool allow_probe = true) noexcept {
    if (!started_) {
      if (!wifi.ready)
        return;
      started_ = owner_.begin();
      if (!started_)
        return;
    }
    const bool probe_was_active = owner_.probeActive();
    owner_.tickProbe(now, wifi);
    if (rebind_pending_) {
      if (!owner_.drained() || !owner_.rebind(pending_))
        return;
      (void)meters_.replaceBindings(pending_.targets);
      explicitly_observed_ = pending_.targets.count != 0U;
      pending_ = {};
      rebind_pending_ = false;
      last_attempt_ = 0U;
      ESP_LOGI("shelly_diag", "runtime_observation_bindings=%u read_only=1",
               static_cast<unsigned>(owner_.config().targets.count));
    }
    const auto& config = owner_.config();
    for (std::size_t i = 0U; i < config.targets.count; ++i) {
      output::ShellySwitchReadback status{};
      std::uint64_t observed{};
      (void)owner_.readObservation(config.endpoints[i], now, wifi, status, observed);
      meters_.publish(i, now, wifi, observed, status);
    }
    // Never start a competing probe while a supervisor/lifecycle command
    // owns the RPC port. The production dispatcher must schedule refresh
    // admission; the diagnostic-only profile may always permit it.
    if (allow_probe && !probe_was_active && config.targets.count && owner_.drained() &&
        wifi.ready &&
        (!last_attempt_ || (now >= last_attempt_ && now - last_attempt_ >= kPeriodMs))) {
      bool actuators = false;
      for (std::size_t i = 0U; i < config.targets.count; ++i)
        actuators |= config.targets.locations[i].channel.actuator;
      if (!actuators) {
        if (owner_.startProbePass(now, wifi, true))
          last_attempt_ = now;
      } else {
        std::size_t selected = 0U;
        std::uint64_t oldest = UINT64_MAX;
        for (std::size_t i = 0U; i < config.targets.count; ++i) {
          output::ShellySwitchReadback status{};
          std::uint64_t observed{};
          if (!owner_.readObservation(config.endpoints[i], now, wifi, status, observed)) {
            selected = i;
            oldest = 0U;
            break;
          }
          if (observed < oldest) {
            oldest = observed;
            selected = i;
          }
        }
        if (owner_.startProbe(config.endpoints[selected], now, wifi, true))
          last_attempt_ = now;
      }
    }
  }

private:
  static ShellyCommissioningConfig
  observationConfig(const ShellyReadOnlyTargets& targets) noexcept {
    ShellyCommissioningConfig result{};
    if (!targets.valid())
      return result;
    result.targets = targets;
    for (std::size_t i = 0U; i < targets.count; ++i) {
      if (targets.locations[i].channel.actuator)
        return {};
      // Presentation-only address space, never allocated to active outputs.
      result.endpoints[i] = static_cast<output::OutputEndpointId>(0x8000U + i);
    }
    return result;
  }

  ShellyCommissioningOwner owner_;
  admin::ShellyMeterSnapshot meters_;
  static constexpr std::uint64_t kPeriodMs = 2000U;
  std::uint64_t last_attempt_{};
  bool started_{};
  bool rebind_pending_{};
  bool explicitly_observed_{};
  ShellyCommissioningConfig pending_{};
};

} // namespace growbox::app::climate_io::runtime
