#pragma once

#include <array>
#include <cstdint>

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime {

struct WifiReadiness {
  bool ready = false;
  std::uint32_t generation = 0U;
  std::array<std::uint8_t, 4U> ipv4{};
};

// One event-loop writer, arbitrary task readers. Readiness, address and
// generation are one coherent snapshot. IP changes invalidate old evidence
// even when the station has not disconnected.
class WifiReadinessState final {
public:
  void observe(bool ready, std::array<std::uint8_t, 4U> ip = {}) noexcept {
    Guard guard(lock_);
    if (state_.generation == kExhausted)
      return;
    if (!ready)
      ip = {};
    if (state_.ready == ready && state_.ipv4 == ip)
      return;
    const auto next = state_.generation + 1U;
    state_ = next == kExhausted ? WifiReadiness{false, next, {}}
                                 : WifiReadiness{ready, next, ip};
  }

  WifiReadiness read() const noexcept {
    Guard guard(lock_);
    return state_;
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
  static constexpr std::uint32_t kExhausted = 0x7fffffffU;
  WifiReadiness state_{};
};

} // namespace growbox::app::climate_io::runtime
