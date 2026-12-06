#pragma once

#include "climate/rf433/ClimateRf433EndpointRegistry.h"
#include "climate/runtime/admin/SocketMaintenanceBridge.h"

namespace growbox::app::climate_io::runtime::admin {

// Isolated Mint maintenance profile only. The existing maintenance owner
// retains all transport and safety authority. This composition neither
// enters maintenance nor authenticates an HTTP caller; the adapter must
// provide a live operator admission epoch and current RF readiness.
// Caller supplies dedicated inventory and response storage with this lifetime;
// on ESP32 those CPU-only bulk objects may use PSRAM. Keep mailbox atomics
// and service metadata in internal memory.
class LocalRfSocketService final {
public:
  LocalRfSocketService(output::OutputMaintenanceControl& owner, SocketApi& inventory,
                       SocketHttpResponseBuffer& response) noexcept
      : inventory_(inventory), http_(response), bridge_(inventory_, owner),
        valid_(owner.valid() && owner.maintenanceOnly() && inventory_.empty() &&
               inventory_.add(rf433::kRemoteSocket1ClimateEndpoint, "rf433-1",
                              SocketTransport::Rf433) &&
               inventory_.add(rf433::kRemoteSocket2ClimateEndpoint, "rf433-2",
                              SocketTransport::Rf433) &&
               inventory_.add(rf433::kRemoteSocket3ClimateEndpoint, "rf433-3",
                              SocketTransport::Rf433)) {}

  bool valid() const noexcept {
    return valid_;
  }

  bool canArm() const noexcept {
    return valid_ && bridge_.idle();
  }

  SocketHttpMailbox& mailbox() noexcept {
    return http_;
  }

  template <typename ReadEpoch, typename ReadRfReady>
  void beforeMaintenanceTick(std::uint64_t now, const ReadEpoch& epoch,
                             const ReadRfReady& rf_ready) noexcept {
    if (valid_)
      bridge_.serviceBeforeTick(http_, now, epoch, [&](auto, auto transport) {
        return transport == SocketTransport::Rf433 && rf_ready();
      });
  }

  template <typename ReadEpoch, typename ReadRfReady>
  void afterMaintenanceTick(const ReadEpoch& epoch, const ReadRfReady& rf_ready) noexcept {
    if (valid_)
      bridge_.serviceAfterTick(epoch, [&](auto, auto transport) {
        return transport == SocketTransport::Rf433 && rf_ready();
      });
  }

private:
  SocketApi& inventory_;
  SocketHttpMailbox http_;
  SocketMaintenanceBridge bridge_;
  const bool valid_;
};

} // namespace growbox::app::climate_io::runtime::admin
