#pragma once

#include "climate/output/OutputTransport.h"

#include <cstdint>
#include <limits>

namespace growbox::app::output {

// Bounded service sequence. The maintenance owner alone authorizes and executes
// each step; this object owns timing/progress, never a transport or a timer task.
class OutputIdentificationSequence final {
public:
  static constexpr unsigned kSteps = 8U;
  static constexpr std::uint64_t kIntervalMs = 2000U;

  bool start(OutputEndpointId endpoint, std::uint64_t now) noexcept {
    if (active_ || !isValidOutputEndpoint(endpoint))
      return false;
    endpoint_ = endpoint;
    completed_ = 0U;
    active_ = true;
    due_ms_ = now;
    return true;
  }
  bool active() const noexcept {
    return active_;
  }
  OutputEndpointId endpoint() const noexcept {
    return endpoint_;
  }
  unsigned completed() const noexcept {
    return completed_;
  }
  bool due(std::uint64_t now) const noexcept {
    return active_ && now >= due_ms_;
  }
  BinaryOutputState nextState() const noexcept {
    return completed_ % 2U == 0U ? BinaryOutputState::On : BinaryOutputState::Off;
  }
  void finishStep(std::uint64_t now) noexcept {
    if (!active_)
      return;
    if (++completed_ == kSteps) {
      active_ = false;
      return;
    }
    const auto limit = std::numeric_limits<std::uint64_t>::max();
    due_ms_ = now > limit - kIntervalMs ? limit : now + kIntervalMs;
  }
  void abort() noexcept {
    active_ = false;
  }

private:
  OutputEndpointId endpoint_{};
  unsigned completed_{0U};
  std::uint64_t due_ms_{0U};
  bool active_{false};
};

} // namespace growbox::app::output
