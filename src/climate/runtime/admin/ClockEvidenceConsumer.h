#pragma once

#include "climate/runtime/admin/ClockTrust.h"
#include "climate/runtime/admin/CycleSnapshotMailbox.h"

namespace growbox::app::climate_io::runtime::admin {

// Single owner. Confirmation must originate from a separately authorized
// operator reference for this exact capture, not a network request.
// A latest-value mailbox can miss invalid samples: reject generation gaps.
class ClockEvidenceConsumer final {
public:
  explicit ClockEvidenceConsumer(ClockTrustPolicy policy) noexcept
      : trust_(policy), max_age_ms_(policy.max_sample_gap_ms) {}

  bool confirm(const CycleSnapshot& sample, std::uint64_t now_ms,
               std::uint64_t reference_at_capture_s) noexcept {
    revoke();
    if (!fresh(sample, now_ms) ||
        !trust_.confirm(sample.evidence.rtc, sample.captured_ms, reference_at_capture_s) ||
        !trust_.trusted(now_ms)) {
      revoke();
      return false;
    }
    remember(sample, now_ms);
    return true;
  }

  bool observe(const CycleSnapshotMailbox& mailbox, std::uint64_t now_ms) noexcept {
    CycleSnapshot sample{};
    if (mailbox.read(now_ms, max_age_ms_, sample) != SnapshotReadStatus::Fresh) {
      revoke();
      return false;
    }
    return observe(sample, now_ms);
  }

  bool observe(const CycleSnapshot& sample, std::uint64_t now_ms) noexcept {
    if (!fresh(sample, now_ms) || now_ms < last_poll_ms_ || sample.boot_id != boot_id_ ||
        !trust_.trusted(sample.captured_ms) || sample.captured_ms < captured_ms_) {
      revoke();
      return false;
    }
    if (sample.generation == generation_) {
      if (sample.captured_ms != captured_ms_ || !sample.evidence.rtc.valid ||
          sample.evidence.rtc.unix_time_s != utc_s_ || !trust_.trusted(now_ms)) {
        revoke();
        return false;
      }
    } else if (generation_ == kMaxWireInteger || sample.generation != generation_ + 1U ||
               !trust_.observe(sample.evidence.rtc, sample.captured_ms) ||
               !trust_.trusted(now_ms)) {
      revoke();
      return false;
    }
    remember(sample, now_ms);
    return true;
  }

  bool trusted(std::uint64_t now_ms) const noexcept {
    return boot_id_ != 0U && now_ms >= last_poll_ms_ && trust_.trusted(now_ms);
  }

  void revoke() noexcept {
    trust_.revoke();
    boot_id_ = 0U;
  }

private:
  bool fresh(const CycleSnapshot& sample, std::uint64_t now_ms) const noexcept {
    return sample.boot_id != 0U && sample.generation != 0U &&
           sample.generation <= kMaxWireInteger && now_ms <= kMaxWireInteger &&
           now_ms >= sample.captured_ms && now_ms - sample.captured_ms <= max_age_ms_;
  }

  void remember(const CycleSnapshot& sample, std::uint64_t now_ms) noexcept {
    boot_id_ = sample.boot_id;
    generation_ = sample.generation;
    captured_ms_ = sample.captured_ms;
    utc_s_ = sample.evidence.rtc.unix_time_s;
    last_poll_ms_ = now_ms;
  }

  ClockTrust trust_;
  const std::uint64_t max_age_ms_;
  std::uint64_t boot_id_ = 0U;
  std::uint64_t generation_ = 0U;
  std::uint64_t captured_ms_ = 0U;
  std::uint64_t utc_s_ = 0U;
  std::uint64_t last_poll_ms_ = 0U;
};

} // namespace growbox::app::climate_io::runtime::admin
