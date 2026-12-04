#pragma once

#include "climate/runtime/admin/ServerOwner.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"

#include <esp_http_server.h>

namespace growbox::app::climate_io::runtime::admin {

// Compile-only adapter. No instance in firmware composition yet.
// The backend and referenced gate/station must outlive all native sessions.
// Only the dedicated owner calls start/stop; HTTP handlers only read evidence.
class EspHealthServer final {
public:
  EspHealthServer(const HealthRequestGate& gate, const RuntimeWifiProvisioningTask& wifi) noexcept
      : gate_(gate), wifi_(wifi) {}
  EspHealthServer(const EspHealthServer&) = delete;
  EspHealthServer& operator=(const EspHealthServer&) = delete;

  ServerStartResult start() noexcept;
  bool stop() noexcept;

private:
  static esp_err_t health(httpd_req_t* request) noexcept;

  const HealthRequestGate& gate_;
  const RuntimeWifiProvisioningTask& wifi_;
  httpd_handle_t handle_ = nullptr;
};

} // namespace growbox::app::climate_io::runtime::admin
