#pragma once

#include "climate/runtime/admin/EspAdminHandler.h"
#include "climate/runtime/admin/NativeClockAdmission.h"
#include "climate/runtime/admin/SocketMaintenanceBridge.h"

#include <atomic>

namespace growbox::app::climate_io::runtime {
class ShellyCommissioningOwner;
} // namespace growbox::app::climate_io::runtime

namespace growbox::app::climate_io::runtime::admin {

// Firmware-lifetime composition; immutable credential and asset storage
// must outlive it. Construction neither starts a task nor admits outputs.
class EspNativeAdmin final {
public:
  using EndpointReady = bool (*)(output::OutputEndpointId, SocketTransport) noexcept;
  using EnabledReader = HealthRequestGate::EnabledReader;

  EspNativeAdmin(const RuntimeWifiProvisioningTask& wifi, const LocalPasswordRecord& password,
                 LocalSessionCrypto::EntropySource entropy, HttpsIdentity identity,
                 std::string_view origin, const CycleSnapshotMailbox& status,
                 output::OutputMaintenanceControl& maintenance, const NativeAdminAsset* assets,
                 std::size_t asset_count, EnabledReader enabled) noexcept;
  EspNativeAdmin(const EspNativeAdmin&) = delete;
  EspNativeAdmin& operator=(const EspNativeAdmin&) = delete;

  // Explicit boot-time launch after binding and credential/trust enrollment.
  // Never run potentially blocking server lifecycle work in the climate tick.
  bool beginServer() noexcept;
  // Only the local commissioning owner may confirm an independent UTC
  // reference for this exact captured sample; no HTTP route to this method.
  bool confirmClock(const CycleSnapshot& sample, std::uint64_t now,
                    std::uint64_t reference_at_capture_s) noexcept;

  // Existing serialized maintenance owner only. Never call tick here.
  SocketApi& inventory() noexcept {
    return inventory_;
  }
  // Boot-time binding before the server owner is started.
  bool bindShelly(ShellyCommissioningOwner& shelly) noexcept;
  void beforeMaintenanceTick(std::uint64_t now, EndpointReady ready, bool rtc_valid) noexcept;
  void afterMaintenanceTick(EndpointReady ready) noexcept;

private:
  static void serverEntry(void* context) noexcept;
  static bool serverEnabled(const void* context) noexcept;
  std::uint64_t liveEpoch() const noexcept;
  output::PhysicalOutputState shellyRelay(ShellyCommissioningOwner* shelly,
                                          output::OutputEndpointId endpoint) const noexcept;
  bool endpointReady(EndpointReady ready, ShellyCommissioningOwner* shelly,
                     output::OutputEndpointId endpoint, SocketTransport transport) const noexcept;

  const RuntimeWifiProvisioningTask& wifi_;
  const EnabledReader enabled_;
  const CycleSnapshotMailbox& status_;
  NativeClockAdmission clock_{{3000U, 30U * 60U * 1000U, 2U}};
  std::atomic<bool> wall_clock_ready_{false};
  ServerOwner server_owner_;
  LocalSessionCrypto crypto_;
  SessionAdmissionMailbox sessions_{};
  SocketHttpResponseBuffer socket_response_{};
  SocketHttpMailbox http_{socket_response_};
  SocketApi inventory_{};
  SocketMaintenanceBridge bridge_;
  EspAdminHandler handler_;
  EspHttpsServer server_;
  ShellyCommissioningOwner* shelly_{nullptr};
  TaskHandle_t server_task_{};
};

} // namespace growbox::app::climate_io::runtime::admin
