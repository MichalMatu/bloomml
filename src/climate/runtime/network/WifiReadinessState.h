#pragma once

#include <atomic>
#include <cstdint>

namespace growbox::app::climate_io::runtime {

struct WifiReadiness {
  bool ready = false;
  std::uint32_t generation = 0U;
};

// One event-loop writer, arbitrary task readers. One atomic word prevents
// torn readiness/generation pairs. Saturation permanently fails closed.
class WifiReadinessState final {
public:
  void observe(bool ready) noexcept {
    const auto previous = word_.load(std::memory_order_relaxed);
    const auto generation = previous >> 1U;
    if (generation == kExhausted)
      return;
    if ((previous & 1U) == static_cast<std::uint32_t>(ready))
      return;
    const auto next = generation + 1U;
    word_.store((next << 1U) | (next != kExhausted && ready ? 1U : 0U),
                std::memory_order_release);
  }

  WifiReadiness read() const noexcept {
    const auto value = word_.load(std::memory_order_acquire);
    return {(value & 1U) != 0U, value >> 1U};
  }

private:
  static constexpr std::uint32_t kExhausted = 0x7fffffffU;
  std::atomic<std::uint32_t> word_{0U};
};

} // namespace growbox::app::climate_io::runtime
