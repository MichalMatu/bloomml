#pragma once

#include "climate/runtime/admin/ProtectedRoutes.h"
#include "climate/runtime/admin/ServerOwner.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"

#include <esp_https_server.h>

namespace growbox::app::climate_io::runtime::admin {

struct HttpsIdentity {
  const std::uint8_t* certificate{};
  std::size_t certificate_size{};
  const std::uint8_t* private_key{};
  std::size_t private_key_size{};
};

// Dedicated serialized HTTP task. The handler is responsible for authenticating
// protected routes, same-origin POSTs, bounded bodies and response admission.
// No handler may call a physical transport. Static assets must be exact matches.
class HttpsRequestHandler {
public:
  virtual ~HttpsRequestHandler() = default;
  virtual bool knownAsset(std::string_view target) const noexcept = 0;
  virtual esp_err_t serve(ProtectedRoute route, httpd_req_t& request,
                          std::uint64_t service) noexcept = 0;
};

// Compile-only TLS transport. Composition must supply qualified volatile
// identity, trust, and request handler before constructing a live instance.
class EspHttpsServer final {
public:
  EspHttpsServer(const HealthRequestGate& gate, const RuntimeWifiProvisioningTask& wifi,
                 HttpsIdentity identity, std::string_view origin,
                 HttpsRequestHandler& handler) noexcept
      : gate_(gate), wifi_(wifi), identity_(identity), origin_(origin), handler_(handler) {}
  EspHttpsServer(const EspHttpsServer&) = delete;
  EspHttpsServer& operator=(const EspHttpsServer&) = delete;

  ServerStartResult start() noexcept;
  bool stop() noexcept;
  bool matchesStation() const noexcept;

  std::uint64_t admission() const noexcept {
    return gate_.admission([this] { return wifi_.readiness(); });
  }

private:
  static esp_err_t dispatch(httpd_req_t* request) noexcept;

  const HealthRequestGate& gate_;
  const RuntimeWifiProvisioningTask& wifi_;
  const HttpsIdentity identity_;
  const std::string_view origin_;
  HttpsRequestHandler& handler_;
  httpd_handle_t handle_ = nullptr;
};

} // namespace growbox::app::climate_io::runtime::admin
