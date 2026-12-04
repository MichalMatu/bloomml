#pragma once

#include "climate/application/ClimateInputContracts.h"
#include "climate/runtime/admin/MeasurementView.h"

namespace growbox::app::climate_io::runtime::admin {

struct ClockTrustPolicy {
  std::uint64_t max_sample_gap_ms = 0U;
  std::uint64_t max_confirmation_age_ms = 0U;
  std::uint64_t max_skew_s = 0U;
};

// Offline, single-owner policy. A valid RTC reading is not itself operator
// confirmation. The caller must establish the authority and freshness of
// the independent UTC reference. No RTC access or SDK wall-clock mutation.
class ClockTrust final {
public:
  explicit ClockTrust(ClockTrustPolicy policy) noexcept : policy_(policy) {}

  bool confirm(const ClimateWallClockSnapshot& rtc, std::uint64_t captured_ms,
               std::uint64_t confirmed_utc_s) noexcept {
    revoke();
    if (policy_.max_sample_gap_ms == 0U || policy_.max_confirmation_age_ms == 0U ||
        policy_.max_sample_gap_ms > policy_.max_confirmation_age_ms ||
        policy_.max_confirmation_age_ms > kMaxWireInteger || policy_.max_skew_s > kMaxWireInteger ||
        !validSample(rtc, captured_ms) || confirmed_utc_s == 0U ||
        confirmed_utc_s > kMaxWireInteger ||
        difference(rtc.unix_time_s, confirmed_utc_s) > policy_.max_skew_s)
      return false;
    anchor_ms_ = captured_ms;
    anchor_utc_s_ = confirmed_utc_s;
    last_ms_ = captured_ms;
    last_utc_s_ = rtc.unix_time_s;
    confirmed_ = true;
    return true;
  }

  bool observe(const ClimateWallClockSnapshot& rtc, std::uint64_t captured_ms) noexcept {
    if (!trusted(captured_ms) || !validSample(rtc, captured_ms) ||
        rtc.unix_time_s < last_utc_s_ ||
        (captured_ms == last_ms_ && rtc.unix_time_s != last_utc_s_)) {
      revoke();
      return false;
    }
    const auto elapsed_s = (captured_ms - anchor_ms_) / 1000U;
    if (elapsed_s > kMaxWireInteger - anchor_utc_s_ ||
        difference(rtc.unix_time_s, anchor_utc_s_ + elapsed_s) > policy_.max_skew_s) {
      revoke();
      return false;
    }
    last_ms_ = captured_ms;
    last_utc_s_ = rtc.unix_time_s;
    return true;
  }

  bool trusted(std::uint64_t now_ms) const noexcept {
    return confirmed_ && now_ms <= kMaxWireInteger && now_ms >= last_ms_ &&
           now_ms - last_ms_ <= policy_.max_sample_gap_ms &&
           now_ms - anchor_ms_ <= policy_.max_confirmation_age_ms;
  }

  void revoke() noexcept {
    confirmed_ = false;
  }

private:
  static bool validSample(const ClimateWallClockSnapshot& rtc, std::uint64_t ms) noexcept {
    return rtc.valid && rtc.unix_time_s != 0U && rtc.unix_time_s <= kMaxWireInteger &&
           ms <= kMaxWireInteger;
  }

  static std::uint64_t difference(std::uint64_t a, std::uint64_t b) noexcept {
    return a >= b ? a - b : b - a;
  }

  const ClockTrustPolicy policy_;
  bool confirmed_ = false;
  std::uint64_t anchor_ms_ = 0U;
  std::uint64_t anchor_utc_s_ = 0U;
  std::uint64_t last_ms_ = 0U;
  std::uint64_t last_utc_s_ = 0U;
};

} // namespace growbox::app::climate_io::runtime::admin
