#pragma once

#include "climate/runtime/network/ShellyReadOnlyHttp.h"
#include "climate/runtime/network/WifiReadinessState.h"

#include <cstdio>
#include <limits>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::uint64_t kShellyMeterLifetimeMs = 10000U;

struct ShellyMeterObservation {
  std::uint32_t wifi_generation{};
  std::uint64_t observed_ms{};
  output::ShellySwitchReadback status{};
};

struct ShellyMeterFrame {
  std::size_t count{};
  ShellyReadOnlyTargets bindings{};
  std::array<ShellyMeterObservation, ShellyReadOnlyTargets::kCapacity> channels{};
};

// Single producer, task-context readers. Copies only under the lock.
// This is presentation evidence, never authority to switch an output.
class ShellyMeterSnapshot final {
public:
  explicit ShellyMeterSnapshot(std::size_t count) noexcept
      : count_(count <= ShellyReadOnlyTargets::kCapacity ? count : 0U) {}
  explicit ShellyMeterSnapshot(ShellyReadOnlyTargets bindings) noexcept
      : count_(bindings.valid() ? bindings.count : 0U),
        bindings_(bindings.valid() ? bindings : ShellyReadOnlyTargets{}) {}
  ShellyMeterSnapshot(const ShellyMeterSnapshot&) = delete;
  ShellyMeterSnapshot& operator=(const ShellyMeterSnapshot&) = delete;

  bool replaceBindings(const ShellyReadOnlyTargets& bindings) noexcept {
    if (bindings.count && !bindings.valid())
      return false;
    Guard guard(lock_);
    bindings_ = bindings.count ? bindings : ShellyReadOnlyTargets{};
    count_ = bindings_.count;
    channels_ = {};
    return true;
  }

  void publish(std::size_t index, std::uint64_t now, WifiReadiness wifi, std::uint64_t observed,
               const output::ShellySwitchReadback& status) noexcept {
    Guard guard(lock_);
    if (index >= count_)
      return;
    if (!wifi.ready || !wifi.generation || !status.available || now < observed ||
        now - observed >= kShellyMeterLifetimeMs ||
        (bindings_.count &&
         !output::sameShellyChannel(status.channel, bindings_.locations[index].channel))) {
      channels_[index] = {};
    } else {
      channels_[index] = {wifi.generation, observed, status};
    }
  }

  ShellyMeterFrame read(std::uint64_t now, WifiReadiness wifi) const noexcept {
    ShellyMeterFrame frame{};
    {
      Guard guard(lock_);
      frame.count = count_;
      frame.bindings = bindings_;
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
  std::size_t count_;
  ShellyReadOnlyTargets bindings_{};
  std::array<ShellyMeterObservation, ShellyReadOnlyTargets::kCapacity> channels_{};
};

// Exact-match lookup in a caller-supplied bounded list. Never enumerate
// configured addresses or reflect arbitrary header text.
inline bool requestedMeterLocator(std::string_view requested, std::string_view locator) noexcept {
  if (requested.size() > 192U || locator.empty())
    return false;
  for (std::size_t n = 0U; n < ShellyReadOnlyTargets::kCapacity && !requested.empty(); ++n) {
    const auto comma = requested.find(',');
    if (requested.substr(0U, comma) == locator)
      return true;
    if (comma == std::string_view::npos)
      break;
    requested.remove_prefix(comma + 1U);
  }
  return false;
}

// Existing redacted response remains unchanged unless an exact, freshly
// verified binding is requested. No MAC, credentials or command authority.
inline std::size_t encodeShellyMeters(const ShellyMeterFrame& frame, std::uint64_t now,
                                      char* buffer, std::size_t capacity,
                                      std::string_view requested = {}) noexcept {
  if (!buffer || !capacity)
    return 0U;
  buffer[0] = 0;
  if (frame.count > frame.channels.size())
    return 0U;
  std::size_t used = 0U;
  auto append = [&](const char* format, auto... args) {
    const auto n = [&] {
      if constexpr (sizeof...(args) == 0U)
        return std::snprintf(buffer + used, capacity - used, "%s", format);
      else
        return std::snprintf(buffer + used, capacity - used, format, args...);
    }();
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
        !number(fresh && s.temperature_c.available, s.temperature_c.value))
      return 0U;
    if (fresh && i < frame.bindings.count && frame.bindings.valid()) {
      const auto& binding = frame.bindings.locations[i];
      if (output::sameShellyChannel(binding.channel, s.channel)) {
        char locator[32]{};
        const auto n = std::snprintf(
            locator, sizeof(locator), "shelly:%u.%u.%u.%u:%u",
            static_cast<unsigned>(binding.ipv4[0]), static_cast<unsigned>(binding.ipv4[1]),
            static_cast<unsigned>(binding.ipv4[2]), static_cast<unsigned>(binding.ipv4[3]),
            static_cast<unsigned>(binding.channel.component));
        if (n > 0 && static_cast<std::size_t>(n) < sizeof(locator) &&
            requestedMeterLocator(requested, locator) && !append(",\"locator\":\"%s\"", locator))
          return 0U;
      }
    }
    if (!append("}"))
      return 0U;
  }
  return append("]}") ? used : 0U;
}

} // namespace growbox::app::climate_io::runtime::admin
