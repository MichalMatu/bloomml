#pragma once

#include "climate/runtime/admin/ClockEvidenceConsumer.h"

namespace growbox::app::climate_io::runtime::admin {

// One local confirmation per commissioning boot. Existing clock evidence
// policy is reused; readers cannot resurrect revoked authority.
class NativeClockAdmission final {
public:
  explicit NativeClockAdmission(ClockTrustPolicy policy) noexcept
      : consumer_(policy), max_age_ms_(policy.max_sample_gap_ms) {}

  bool confirm(const CycleSnapshot& sample, std::uint64_t now,
               std::uint64_t reference_at_capture_s) noexcept {
    Guard guard(lock_);
    if (confirmed_ || !consumer_.confirm(sample, now, reference_at_capture_s))
      return false;
    confirmed_ = true;
    return true;
  }

  void observe(const CycleSnapshotMailbox& mailbox, std::uint64_t now) noexcept {
    CycleSnapshot sample{};
    const auto fresh = mailbox.read(now, max_age_ms_, sample) == SnapshotReadStatus::Fresh;
    Guard guard(lock_);
    if (!confirmed_ || revoked_)
      return;
    if (!fresh || !consumer_.observe(sample, now)) {
      consumer_.revoke();
      revoked_ = true;
    }
  }

  bool trusted(std::uint64_t now) const noexcept {
    return trustedNow([now] { return now; });
  }

  // Capture monotonic time under the same guard as the observation. A
  // concurrent reader must not compare a pre-observation time to newer state.
  template <typename Clock> bool trustedNow(const Clock& clock) const noexcept {
    Guard guard(lock_);
    if (!confirmed_ || revoked_)
      return false;
    if (!consumer_.trusted(clock())) {
      revoked_ = true;
      return false;
    }
    return true;
  }

  void revoke() noexcept {
    Guard guard(lock_);
    if (confirmed_) {
      consumer_.revoke();
      revoked_ = true;
    }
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
  mutable Lock lock_;
#endif
  ClockEvidenceConsumer consumer_;
  const std::uint64_t max_age_ms_;
  bool confirmed_{false};
  mutable bool revoked_{false};
};

} // namespace growbox::app::climate_io::runtime::admin
