#pragma once

#include "climate/runtime/admin/ShellyMeterSnapshot.h"
#include "climate/runtime/network/ShellyDiagnosticPass.h"
#include "climate/runtime/network/ShellyReadOnlyWorker.h"

#include <esp_log.h>

namespace growbox::app::climate_io::runtime {

// Bounded recurring observations on the existing worker. No output authority or blocking HTTP.
class LocalShellyDiagnostic final {
public:
  explicit LocalShellyDiagnostic(ShellyReadOnlyTargets targets) noexcept
      : pass_(targets), count_(targets.count), meters_(targets) {}

  const admin::ShellyMeterSnapshot& meters() const noexcept {
    return meters_;
  }

  bool requestTargets(const ShellyReadOnlyTargets& targets) noexcept {
    if (rebind_pending_ || (targets.count && !targets.valid()))
      return false;
    for (std::size_t i = 0U; i < targets.count; ++i)
      if (targets.locations[i].channel.actuator)
        return false;
    pending_ = targets.count ? targets : ShellyReadOnlyTargets{};
    rebind_pending_ = true;
    pass_.cancelForRebind();
    (void)meters_.replaceBindings({});
    return true;
  }

  void tick(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (rebind_pending_) {
      pass_.tick(now, wifi); // drain cancelled read, never start another task
      if (!pass_.replaceTargets(pending_))
        return;
      count_ = pending_.count;
      (void)meters_.replaceBindings(pending_);
      pending_ = {};
      rebind_pending_ = false;
      reported_ = {};
      last_attempt_ = now;
      if (started_ && count_ && wifi.ready)
        (void)pass_.restart(now, wifi);
      ESP_LOGI("shelly_diag", "runtime_observation_bindings=%u read_only=1",
               static_cast<unsigned>(count_));
    }
    if (!count_)
      return;
    if (!started_) {
      if (!wifi.ready || wifi.generation == 0U)
        return;
      started_ = true;
      (void)pass_.start(now, wifi);
      last_attempt_ = now;
    }
    pass_.tick(now, wifi);
    for (std::size_t i = 0; i < count_ && i < reported_.size(); ++i) {
      ShellyDiagnosticPass<ShellyReadOnlyWorker>::ChannelResult result{};
      if (!pass_.readResult(i, now, wifi, result))
        continue;
      if (result.state != ShellyProbeState::Completed && result.state != ShellyProbeState::Failed &&
          result.state != ShellyProbeState::Expired)
        continue;
      // Publish terminal evidence before starting the next pass. Read-time
      // age and generation checks remain mandatory while a pass is pending.
      meters_.publish(i, now, wifi, result.observed_ms, result.status);
      if (reported_[i])
        continue;
      reported_[i] = true;
      const auto& s = result.status;
      ESP_LOGI("shelly_diag",
               "channel=%u state=%u available=%u output=%u has_power=%u power_w=%.3f failure=%u "
               "observed_ms=%llu has_voltage=%u voltage_v=%.3f has_current=%u current_a=%.4f "
               "has_energy=%u energy_wh=%.3f has_temperature=%u temperature_c=%.2f",
               static_cast<unsigned>(i), static_cast<unsigned>(result.state), s.available, s.output,
               s.has_power, static_cast<double>(s.power_w),
               static_cast<unsigned>(result.diagnostic.failure),
               static_cast<unsigned long long>(result.observed_ms), s.voltage_v.available,
               static_cast<double>(s.voltage_v.value), s.current_a.available,
               static_cast<double>(s.current_a.value), s.energy_wh.available,
               static_cast<double>(s.energy_wh.value), s.temperature_c.available,
               static_cast<double>(s.temperature_c.value));
    }
    if (!pass_.active() && wifi.ready && now >= last_attempt_ && now - last_attempt_ >= kPeriodMs) {
      last_attempt_ = now;
      if (pass_.restart(now, wifi))
        reported_ = {};
    }
  }

private:
  ShellyDiagnosticPass<ShellyReadOnlyWorker> pass_;
  std::size_t count_;
  admin::ShellyMeterSnapshot meters_;
  std::array<bool, ShellyReadOnlyTargets::kCapacity> reported_{};
  static constexpr std::uint64_t kPeriodMs = 8000U;
  std::uint64_t last_attempt_{};
  bool started_{};
  bool rebind_pending_{};
  ShellyReadOnlyTargets pending_{};
};

} // namespace growbox::app::climate_io::runtime
