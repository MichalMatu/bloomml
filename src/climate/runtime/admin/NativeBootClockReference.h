#pragma once

#include <cstdint>
#include <limits>

namespace growbox::app::climate_io::runtime::admin {

// Independent UTC supplied by the local operator immediately before the
// private frame. This is only an initial reference for the existing RTC
// consumer, not a second time authority or an RTC write.
struct NativeBootClockReference {
  std::uint64_t utc_s{};
  std::uint64_t received_ms{};

  bool atCapture(std::uint64_t captured_ms, std::uint64_t& reference) const noexcept {
    reference = 0U;
    constexpr std::uint64_t max_age_ms = 120000U;
    constexpr std::uint64_t min_utc_s = 1577836800U; // 2020-01-01 UTC
    constexpr std::uint64_t max_utc_s = 4102444799U; // 2099-12-31 UTC
    if (utc_s < min_utc_s || utc_s > max_utc_s || captured_ms < received_ms ||
        captured_ms - received_ms > max_age_ms)
      return false;
    const auto seconds = (captured_ms - received_ms) / 1000U;
    if (seconds > max_utc_s - utc_s)
      return false;
    reference = utc_s + seconds;
    return true;
  }
};

} // namespace growbox::app::climate_io::runtime::admin
