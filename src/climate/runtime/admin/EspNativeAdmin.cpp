#include "climate/runtime/admin/EspNativeAdmin.h"

#include "climate/runtime/admin/ShellySocketInventory.h"
#include "climate/runtime/network/ShellyReadOnlyWorker.h"

#include <esp_timer.h>
#include <new>

namespace growbox::app::climate_io::runtime::admin {

EspNativeAdmin::EspNativeAdmin(const RuntimeWifiProvisioningTask& wifi,
                               const LocalPasswordRecord& password,
                               LocalSessionCrypto::EntropySource entropy, HttpsIdentity identity,
                               std::string_view origin, const CycleSnapshotMailbox& status,
                               output::OutputMaintenanceControl& maintenance,
                               const NativeAdminAsset* assets, std::size_t asset_count) noexcept
    : wifi_(wifi), crypto_(password, entropy), bridge_(inventory_, maintenance),
      handler_(server_owner_.healthGate(), wifi, crypto_, sessions_, http_, status, origin, assets,
               asset_count),
      server_(server_owner_.healthGate(), wifi, identity, handler_) {}

void EspNativeAdmin::serviceServerOnce(EnabledReader enabled) noexcept {
  serviceServer([enabled] { return enabled != nullptr && enabled(); });
}

// Link-only probe: never called by the firmware. Retain the actual constructor
// and server service path so unresolved SDK symbols cannot hide behind GC.
extern "C" void bloomml_native_admin_link_probe(
    void* storage, const RuntimeWifiProvisioningTask& wifi, const LocalPasswordRecord& password,
    LocalSessionCrypto::EntropySource entropy, HttpsIdentity identity, std::string_view origin,
    const CycleSnapshotMailbox& status, output::OutputMaintenanceControl& maintenance,
    const NativeAdminAsset* assets, std::size_t count,
    EspNativeAdmin::EnabledReader enabled) noexcept {
  auto* admin = new (storage)
      EspNativeAdmin(wifi, password, entropy, identity, origin, status, maintenance, assets, count);
  admin->serviceServerOnce(enabled);
}

std::uint64_t EspNativeAdmin::liveEpoch() const noexcept {
  const auto service = server_.admission();
  const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
  const auto epoch = sessions_.read(service, now);
  return server_.admission() == service ? epoch : 0U;
}

output::PhysicalOutputState
EspNativeAdmin::shellyRelay(ShellyCommissioningOwner* shelly,
                            output::OutputEndpointId endpoint) const noexcept {
  output::ShellySwitchReadback status{};
  const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
  if (!shelly || !shelly->readProbe(endpoint, now, wifi_.readiness(), status))
    return output::PhysicalOutputState::Unknown;
  return status.output ? output::PhysicalOutputState::On : output::PhysicalOutputState::Off;
}

bool EspNativeAdmin::endpointReady(EndpointReady ready, ShellyCommissioningOwner* shelly,
                                   output::OutputEndpointId endpoint,
                                   SocketTransport transport) const noexcept {
  return ready && ready(endpoint, transport) &&
         (transport == SocketTransport::Rf433 ||
          shellyRelay(shelly, endpoint) != output::PhysicalOutputState::Unknown);
}

bool EspNativeAdmin::bindShelly(ShellyCommissioningOwner& shelly) noexcept {
  if (shelly_ || !shelly.transport() || !populateShellySockets(inventory_, shelly.config()))
    return false;
  shelly_ = &shelly;
  return true;
}

void EspNativeAdmin::beforeMaintenanceTick(std::uint64_t now, EndpointReady ready) noexcept {
  auto* const shelly = shelly_;
  if (shelly)
    shelly->tickProbe(now, wifi_.readiness());
  const auto evidence = [this, ready, shelly](auto endpoint, auto transport) {
    return endpointReady(ready, shelly, endpoint, transport);
  };
  bridge_.serviceBeforeTick(
      http_, now, [this] { return liveEpoch(); }, evidence,
      [&] {
        inventory_.projectShellyRelays(
            [&](auto endpoint) { return shellyRelay(shelly, endpoint); });
      });
  if (inventory_.takeRefresh() && shelly && bridge_.idle() && liveEpoch() != 0U)
    (void)shelly->startProbePass(now, wifi_.readiness());
}

void EspNativeAdmin::afterMaintenanceTick(EndpointReady ready) noexcept {
  auto* const shelly = shelly_;
  const auto evidence = [this, ready, shelly](auto endpoint, auto transport) {
    return endpointReady(ready, shelly, endpoint, transport);
  };
  bridge_.serviceAfterTick([this] { return liveEpoch(); }, evidence);
}

} // namespace growbox::app::climate_io::runtime::admin
