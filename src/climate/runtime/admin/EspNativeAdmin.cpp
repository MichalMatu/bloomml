#include "climate/runtime/admin/EspNativeAdmin.h"

#include <esp_timer.h>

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

std::uint64_t EspNativeAdmin::liveEpoch() const noexcept {
  const auto service = server_.admission();
  const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
  const auto epoch = sessions_.read(service, now);
  return server_.admission() == service ? epoch : 0U;
}

void EspNativeAdmin::beforeMaintenanceTick(std::uint64_t now, EndpointReady ready) noexcept {
  const auto evidence = [ready](auto endpoint, auto transport) {
    return ready != nullptr && ready(endpoint, transport);
  };
  bridge_.serviceBeforeTick(http_, now, [this] { return liveEpoch(); }, evidence);
}

void EspNativeAdmin::afterMaintenanceTick(EndpointReady ready) noexcept {
  const auto evidence = [ready](auto endpoint, auto transport) {
    return ready != nullptr && ready(endpoint, transport);
  };
  bridge_.serviceAfterTick([this] { return liveEpoch(); }, evidence);
}

} // namespace growbox::app::climate_io::runtime::admin
