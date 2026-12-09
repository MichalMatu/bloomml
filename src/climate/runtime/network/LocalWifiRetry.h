#pragma once

#include <cstdint>

namespace growbox::app::climate_io::runtime {

// Owner-task-only retry pacing; neither driver ownership nor an IP claim.
// Allow a bounded DHCP/association window after an accepted request. Never
// force a disconnect, even if the request has not yielded readiness yet.
class LocalWifiRetry final {
public:
  void attempted(std::uint64_t now_ms, bool accepted) noexcept {
    last_attempt_ms_ = now_ms;
    wait_ms_ = accepted ? 30'000U : 10'000U;
  }

  void matched() noexcept {
    wait_ms_ = 0U;
  }

  bool due(std::uint64_t now_ms) const noexcept {
    return wait_ms_ == 0U || (now_ms >= last_attempt_ms_ && now_ms - last_attempt_ms_ >= wait_ms_);
  }

private:
  std::uint64_t last_attempt_ms_{};
  std::uint32_t wait_ms_{};
};

} // namespace growbox::app::climate_io::runtime
