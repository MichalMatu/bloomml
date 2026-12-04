#pragma once

#include <cstdint>
#include <limits>

namespace growbox::app::climate_io::runtime::admin {

// Single authentication owner; all calls must be serialized. This class
// manages only timing and admission metadata. It never authenticates a
// password, generates a token, or authorizes a request by itself.
class LocalLoginPolicy final {
public:
  static constexpr std::uint64_t kAttemptIntervalMs = 2000U;
  static constexpr std::uint64_t kSessionLifetimeMs = 30U * 60U * 1000U;

  bool beginAttempt(std::uint64_t now_ms, std::uint64_t admission) noexcept {
    if (!observe(now_ms, admission) || pending_ || now_ms < next_attempt_ms_ ||
        now_ms > std::numeric_limits<std::uint64_t>::max() - kAttemptIntervalMs)
      return false;
    next_attempt_ms_ = now_ms + kAttemptIntervalMs;
    pending_ = true;
    return true;
  }

  // Only after verified credentials AND successful secure token generation.
  // A failed attempt leaves the existing session unchanged.
  bool completeAttempt(std::uint64_t now_ms, std::uint64_t admission,
                       bool verified_and_token_ready) noexcept {
    if (!observe(now_ms, admission) || !pending_)
      return false;
    pending_ = false;
    if (!verified_and_token_ready ||
        now_ms > std::numeric_limits<std::uint64_t>::max() - kSessionLifetimeMs)
      return false;
    session_until_ms_ = now_ms + kSessionLifetimeMs;
    return true;
  }

  // The caller must additionally compare the current secret token in
  // constant time. This is not an authentication decision.
  bool sessionWindow(std::uint64_t now_ms, std::uint64_t admission) noexcept {
    return observe(now_ms, admission) && session_until_ms_ != 0U && now_ms < session_until_ms_;
  }

  std::uint64_t sessionDeadline() const noexcept {
    return session_until_ms_;
  }

  void revoke() noexcept {
    pending_ = false;
    session_until_ms_ = 0U;
  }

private:
  bool observe(std::uint64_t now_ms, std::uint64_t admission) noexcept {
    if (clock_failed_ || now_ms < last_ms_) {
      clock_failed_ = true;
      revoke();
      return false;
    }
    last_ms_ = now_ms;
    if (admission != admission_) {
      revoke();
      if (admission != 0U && admission <= highest_admission_) {
        admission_ = 0U;
        return false;
      }
      admission_ = admission;
      if (admission > highest_admission_)
        highest_admission_ = admission;
    }
    if (admission_ == 0U)
      return false;
    if (now_ms >= session_until_ms_)
      session_until_ms_ = 0U;
    return true;
  }

  std::uint64_t admission_ = 0U;
  std::uint64_t highest_admission_ = 0U;
  std::uint64_t last_ms_ = 0U;
  std::uint64_t next_attempt_ms_ = 0U;
  std::uint64_t session_until_ms_ = 0U;
  bool pending_ = false;
  bool clock_failed_ = false;
};

} // namespace growbox::app::climate_io::runtime::admin
