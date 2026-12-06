#pragma once

#include "climate/runtime/admin/NativeAdminAssets.h"
#include "climate/runtime/admin/NativeStatusRead.h"
#include "climate/runtime/admin/ServerOwner.h"
#include "climate/runtime/admin/ShellyMeterSnapshot.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"

#include <array>
#include <esp_http_server.h>

namespace growbox::app::climate_io::runtime::admin {

// Local read-only panel. One server lifecycle, one existing cycle snapshot.
// No login, credential ingress, output requests or network I/O on the control tick.
class EspLocalHttpPanel final {
public:
  EspLocalHttpPanel(RuntimeWifiProvisioningTask& wifi, const CycleSnapshotMailbox& status,
                    const ShellyMeterSnapshot* meters = nullptr) noexcept
      : wifi_(wifi), status_(status), meters_(meters) {}
  static constexpr std::uint32_t taskStackBytes() noexcept {
    return 4096U;
  }
  static constexpr std::uint32_t serverStackBytes() noexcept {
    return 8192U;
  }
  bool begin() noexcept;
  ServerStartResult start() noexcept;
  bool stop() noexcept;

private:
  static void entry(void* context) noexcept;
  static esp_err_t dispatch(httpd_req_t* request) noexcept;
  bool hostMatches(httpd_req_t& request) const noexcept;
  bool setupClient(httpd_req_t& request, bool require_origin) const noexcept;
  const NativeAdminAsset* findAsset(std::string_view target) const noexcept;

  RuntimeWifiProvisioningTask& wifi_;
  const CycleSnapshotMailbox& status_;
  const ShellyMeterSnapshot* const meters_;
  ServerOwner owner_{};
  httpd_handle_t handle_{};
  TaskHandle_t task_{};
  const NativeAdminAsset* assets_{};
  std::size_t count_{};
  static constexpr std::size_t kResponseBytes = 16384U;
  char* response_{};
};

} // namespace growbox::app::climate_io::runtime::admin
