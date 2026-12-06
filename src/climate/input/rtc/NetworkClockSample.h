#pragma once

#include <cstdint>

namespace growbox::app::climate_io::runtime {

// A completed network-time observation is not authenticated clock admission.
// Only the existing RTC owner may consume it, under separate recovery policy.
struct NetworkClockSample {
  std::uint64_t utc_s{};
  std::uint64_t received_ms{};
  std::uint32_t station_generation{};
};

inline constexpr std::uint64_t kNetworkClockMinUtc = 1577836800U; // 2020-01-01
inline constexpr std::uint64_t kNetworkClockMaxUtc = 4102444799U; // 2099-12-31
inline constexpr std::uint64_t kNetworkClockMaxSampleAgeMs = 10000U;

// Accept only fresh observations from the current connected station
// generation. Return zero on rejection, never substitute a guessed time.
inline bool networkClockAtCapture(const NetworkClockSample& sample, bool station_ready,
                                  std::uint32_t station_generation, std::uint64_t now_ms,
                                  std::uint64_t& utc_s) noexcept {
  utc_s = 0U;
  if (!station_ready || station_generation == 0U ||
      sample.station_generation != station_generation || now_ms < sample.received_ms ||
      now_ms - sample.received_ms > kNetworkClockMaxSampleAgeMs ||
      sample.utc_s < kNetworkClockMinUtc || sample.utc_s > kNetworkClockMaxUtc)
    return false;
  const auto elapsed_s = (now_ms - sample.received_ms) / 1000U;
  if (elapsed_s > kNetworkClockMaxUtc - sample.utc_s)
    return false;
  utc_s = sample.utc_s + elapsed_s;
  return true;
}

} // namespace growbox::app::climate_io::runtime
