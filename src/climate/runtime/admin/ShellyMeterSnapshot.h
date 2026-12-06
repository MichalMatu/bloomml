#pragma once

#include "climate/runtime/network/ShellyReadOnlyHttp.h"
#include "climate/runtime/network/WifiReadinessState.h"

#include <cstdio>
#include <limits>

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::uint64_t kShellyMeterLifetimeMs = 10000U;

struct ShellyMeterObservation {
  std::uint32_t wifi_generation{};
  std::uint64_t observed_ms{};
  output::ShellySwitchReadback status{};
};

struct ShellyMeterFrame {
  std::size_t count{};
  std::array<ShellyMeterObservation, ShellyReadOnlyTargets::kCapacity> channels{};
};

// Single producer, task-context readers. Copies only under the lock.
// This is presentation evidence, never authority to switch an output.
class ShellyMeterSnapshot final {
public:
  explicit ShellyMeterSnapshot(std::size_t count) noexcept
      : count_(count <= ShellyReadOnlyTargets::kCapacity ? count : 0U) {}
  ShellyMeterSnapshot(const ShellyMeterSnapshot&) = delete;
  ShellyMeterSnapshot& operator=(const ShellyMeterSnapshot&) = delete;

  void publish(std::size_t index, std::uint64_t now, WifiReadiness wifi, std::uint64_t observed,
               const output::ShellySwitchReadback& status) noexcept {
    if (index >= count_)
      return;
    Guard guard(lock_);
    if (!wifi.ready || !wifi.generation || !status.available || now < observed ||
        now - observed >= kShellyMeterLifetimeMs) {
      channels_[index] = {};
    } else {
      channels_[index] = {wifi.generation, observed, status};
    }
  }

  ShellyMeterFrame read(std::uint64_t now, WifiReadiness wifi) const noexcept {
    ShellyMeterFrame frame{};
    frame.count = count_;
    {
      Guard guard(lock_);
      frame.channels = channels_;
    }
    for (auto& sample : frame.channels) {
      if (!sample.status.available || !wifi.ready || !wifi.generation ||
          sample.wifi_generation != wifi.generation || now < sample.observed_ms ||
          now - sample.observed_ms >= kShellyMeterLifetimeMs)
        sample = {};
    }
    return frame;
  }

private:
#ifdef ESP_PLATFORM
  using Lock = portMUX_TYPE;
  class Guard final {
  public:
    explicit Guard(Lock& lock) noexcept : lock_(lock) {
      portENTER_CRITICAL(&lock_);
    }
    ~Guard() {
      portEXIT_CRITICAL(&lock_);
    }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

  private:
    Lock& lock_;
  };
  mutable Lock lock_ = portMUX_INITIALIZER_UNLOCKED;
#else
  using Lock = std::mutex;
  using Guard = std::lock_guard<Lock>;
  mutable Lock lock_{};
#endif
  const std::size_t count_;
  std::array<ShellyMeterObservation, ShellyReadOnlyTargets::kCapacity> channels_{};
};

// Encode only logical channel index and measurements. No MAC, IP, role,
// credentials, inferred load state or write capability in the response.
inline std::size_t encodeShellyMeters(const ShellyMeterFrame& frame, std::uint64_t now,
                                      char* buffer, std::size_t capacity) noexcept {
  if (!buffer || !capacity)
    return 0U;
  buffer[0] = 0;
  if (frame.count > frame.channels.size())
    return 0U;
  std::size_t used = 0U;
  auto append = [&](const char* format, auto... args) {
    const auto n = std::snprintf(buffer + used, capacity - used, format, args...);
    if (n < 0 || static_cast<std::size_t>(n) >= capacity - used)
      return false;
    used += static_cast<std::size_t>(n);
    return true;
  };
  const auto number = [&](bool available, float value) {
    return available && std::isfinite(value) ? append("%.9g", static_cast<double>(value))
                                             : append("null");
  };
  if (!append("{\"kind\":\"bloomml.shelly-meters\",\"schema_version\":1,\"channels\":["))
    return 0U;
  for (std::size_t i = 0; i < frame.count; ++i) {
    const auto& sample = frame.channels[i];
    const auto& s = sample.status;
    const bool fresh = s.available && now >= sample.observed_ms &&
                       now - sample.observed_ms < kShellyMeterLifetimeMs;
    if (!append("%s{\"channel\":%u,\"available\":%s,\"age_ms\":", i ? "," : "",
                static_cast<unsigned>(i), fresh ? "true" : "false") ||
        !(fresh ? append("%llu", static_cast<unsigned long long>(now - sample.observed_ms))
                : append("null")) ||
        !append(",\"output\":%s,\"power_w\":", fresh ? (s.output ? "true" : "false") : "null") ||
        !number(fresh && s.has_power, s.power_w) || !append(",\"voltage_v\":") ||
        !number(fresh && s.voltage_v.available, s.voltage_v.value) || !append(",\"current_a\":") ||
        !number(fresh && s.current_a.available, s.current_a.value) || !append(",\"energy_wh\":") ||
        !number(fresh && s.energy_wh.available, s.energy_wh.value) ||
        !append(",\"temperature_c\":") ||
        !number(fresh && s.temperature_c.available, s.temperature_c.value) || !append("}"))
      return 0U;
  }
  return append("]}") ? used : 0U;
}

} // namespace growbox::app::climate_io::runtime::admin
