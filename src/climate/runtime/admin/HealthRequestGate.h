#pragma once

#include "climate/runtime/admin/ServerLifecycle.h"
#include "climate/runtime/network/WifiReadinessState.h"

#include <atomic>

namespace growbox::app::climate_io::runtime::admin {

// Published only by the server lifecycle owner. HTTP workers must also
// consult current station readiness, not a cached admission alone.
// This gate is for the constant public health response, NOT authentication.
class HealthRequestGate final {
public:
  void publish(const ServerLifecycle& lifecycle) noexcept {
    generation_.store(lifecycle.admittedStationGeneration(), std::memory_order_release);
  }

  void revoke() noexcept {
    generation_.store(0U, std::memory_order_release);
  }

  template <typename ReadinessReader>
  HealthRoute classify(const ReadinessReader& read_readiness, std::string_view method,
                       std::string_view target) const noexcept {
    if (classifyHealthRoute(true, method, target) != HealthRoute::Liveness)
      return HealthRoute::Reject;
    const auto admitted = generation_.load(std::memory_order_acquire);
    if (admitted == 0U)
      return HealthRoute::Reject;
    const WifiReadiness station = read_readiness();
    const auto current = generation_.load(std::memory_order_acquire);
    return station.ready && station.generation == admitted && current == admitted
               ? HealthRoute::Liveness
               : HealthRoute::Reject;
  }

private:
  std::atomic<std::uint32_t> generation_{0U};
};

} // namespace growbox::app::climate_io::runtime::admin
