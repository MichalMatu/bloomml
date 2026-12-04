#pragma once

#include "climate/runtime/admin/ServerLifecycle.h"
#include "climate/runtime/network/WifiReadinessState.h"

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime::admin {

// Published only by the server lifecycle owner. Readers check live station
// readiness. The service identity changes on every admitted server restart,
// even on the same station. This is not authentication or proof of TLS.
class HealthRequestGate final {
public:
  using EnabledReader = bool (*)() noexcept;
  // Optional immutable, nonblocking live trust reader. Revocation must
  // remain latched until the lifecycle owner observes it.
  explicit HealthRequestGate(EnabledReader enabled = nullptr) noexcept : enabled_(enabled) {}
  using ContextReader = bool (*)(const void*) noexcept;
  HealthRequestGate(ContextReader enabled, const void* context) noexcept
      : contextual_(enabled), context_(context) {}

  void publish(const ServerLifecycle& lifecycle) noexcept {
    Guard guard(lock_);
    grant_ = {lifecycle.admittedService(), lifecycle.admittedStationGeneration()};
  }

  void revoke() noexcept {
    Guard guard(lock_);
    grant_ = {};
  }

  template <typename ReadinessReader>
  std::uint64_t admission(const ReadinessReader& read_readiness) const noexcept {
    const auto before = snapshot();
    if (before.service == 0U || !enabled())
      return 0U;
    const WifiReadiness station = read_readiness();
    const auto after = snapshot();
    if (!station.ready || station.generation != before.station || after.service != before.service ||
        after.station != before.station || !enabled())
      return 0U;
    return before.service;
  }

  template <typename ReadinessReader>
  HealthRoute classify(const ReadinessReader& read_readiness, std::string_view method,
                       std::string_view target) const noexcept {
    return classifyHealthRoute(admission(read_readiness) != 0U, method, target);
  }

private:
  struct Grant {
    std::uint64_t service{};
    std::uint32_t station{};
  };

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

  Grant snapshot() const noexcept {
    Guard guard(lock_);
    return grant_;
  }

  bool enabled() const noexcept {
    return contextual_ ? contextual_(context_) : !enabled_ || enabled_();
  }
  const EnabledReader enabled_{nullptr};
  const ContextReader contextual_{nullptr};
  const void* const context_{nullptr};
  Grant grant_{};
};

} // namespace growbox::app::climate_io::runtime::admin
