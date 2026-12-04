#pragma once

#include "climate/runtime/admin/EspAdminHandler.h"
#include "climate/runtime/admin/SocketMaintenanceBridge.h"

namespace growbox::app::climate_io::runtime {
class ShellyCommissioningOwner;
} // namespace growbox::app::climate_io::runtime

namespace growbox::app::climate_io::runtime::admin {

// Firmware-lifetime composition; immutable credential and asset storage
// must outlive it. Construction neither starts a task nor admits outputs.
class EspNativeAdmin final {
public:
  using EndpointReady = bool (*)(output::OutputEndpointId, SocketTransport) noexcept;

  EspNativeAdmin(const RuntimeWifiProvisioningTask& wifi, const LocalPasswordRecord& password,
                 LocalSessionCrypto::EntropySource entropy, HttpsIdentity identity,
                 std::string_view origin, const CycleSnapshotMailbox& status,
                 output::OutputMaintenanceControl& maintenance, const NativeAdminAsset* assets,
                 std::size_t asset_count) noexcept;
  EspNativeAdmin(const EspNativeAdmin&) = delete;
  EspNativeAdmin& operator=(const EspNativeAdmin&) = delete;

  using EnabledReader = bool (*)() noexcept;
  void serviceServerOnce(EnabledReader enabled) noexcept;

  // Dedicated server lifecycle owner only. Live enable predicate includes
  // commissioning/trust admission; rechecked after blocking SDK operations.
  template <typename Enabled> void serviceServer(const Enabled& enabled) noexcept {
    server_owner_.service(enabled, [this] { return wifi_.readiness(); }, server_);
  }

  // Existing serialized maintenance owner only. Never call tick here.
  SocketApi& inventory() noexcept {
    return inventory_;
  }
  // Boot-time binding before the server owner is started.
  bool bindShelly(ShellyCommissioningOwner& shelly) noexcept;
  void beforeMaintenanceTick(std::uint64_t now, EndpointReady ready) noexcept;
  void afterMaintenanceTick(EndpointReady ready) noexcept;

private:
  std::uint64_t liveEpoch() const noexcept;
  output::PhysicalOutputState shellyRelay(ShellyCommissioningOwner* shelly,
                                          output::OutputEndpointId endpoint) const noexcept;
  bool endpointReady(EndpointReady ready, ShellyCommissioningOwner* shelly,
                     output::OutputEndpointId endpoint, SocketTransport transport) const noexcept;

  const RuntimeWifiProvisioningTask& wifi_;
  ServerOwner server_owner_{};
  LocalSessionCrypto crypto_;
  SessionAdmissionMailbox sessions_{};
  SocketHttpMailbox http_{};
  SocketApi inventory_{};
  SocketMaintenanceBridge bridge_;
  EspAdminHandler handler_;
  EspHttpsServer server_;
  ShellyCommissioningOwner* shelly_{nullptr};
};

} // namespace growbox::app::climate_io::runtime::admin
