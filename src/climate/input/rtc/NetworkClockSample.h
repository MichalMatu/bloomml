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

enum class NetworkClockCorrection { NotReady, Recover, Correct, InSync, LargeSkew, RateLimited };
inline constexpr std::uint64_t kNetworkClockRtcMaxAgeMs = 3000U;
inline constexpr std::uint64_t kNetworkClockCorrectionIntervalMs = 86400000U;

// Local locked-profile policy only. Network time is unauthenticated.
// A healthy RTC is not replaced on a large discrepancy.
inline NetworkClockCorrection
networkClockCorrection(std::uint64_t utc_s, std::uint64_t now_ms, bool rtc_available,
                       bool rtc_trusted, std::uint32_t rtc_reads, std::uint64_t rtc_read_ms,
                       std::uint64_t rtc_utc_s, bool corrected_this_boot,
                       std::uint64_t corrected_ms) noexcept {
  if (utc_s < kNetworkClockMinUtc || utc_s > kNetworkClockMaxUtc || !rtc_available ||
      rtc_reads == 0U || now_ms < rtc_read_ms || now_ms - rtc_read_ms > kNetworkClockRtcMaxAgeMs)
    return NetworkClockCorrection::NotReady;
  if (!rtc_trusted)
    return NetworkClockCorrection::Recover;
  const auto elapsed_s = (now_ms - rtc_read_ms) / 1000U;
  if (rtc_utc_s < kNetworkClockMinUtc || rtc_utc_s > kNetworkClockMaxUtc ||
      elapsed_s > kNetworkClockMaxUtc - rtc_utc_s)
    return NetworkClockCorrection::LargeSkew;
  const auto current = rtc_utc_s + elapsed_s;
  const auto skew = current > utc_s ? current - utc_s : utc_s - current;
  if (skew <= 2U)
    return NetworkClockCorrection::InSync;
  if (skew > 300U)
    return NetworkClockCorrection::LargeSkew;
  if (corrected_this_boot &&
      (now_ms < corrected_ms || now_ms - corrected_ms < kNetworkClockCorrectionIntervalMs))
    return NetworkClockCorrection::RateLimited;
  return NetworkClockCorrection::Correct;
}

} // namespace growbox::app::climate_io::runtime
