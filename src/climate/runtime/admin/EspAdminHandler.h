#pragma once

#include "climate/runtime/admin/EspHttpsServer.h"
#include "climate/runtime/admin/LocalSessionCrypto.h"
#include "climate/runtime/admin/NativeStatusRead.h"
#include "climate/runtime/admin/SocketHttpMailbox.h"

namespace growbox::app::climate_io::runtime::admin {

struct NativeAdminAsset {
  std::string_view target;
  const char* content_type{};
  const char* content_encoding{};
  const char* data{};
  std::size_t size{};
};

// One HTTPS task owns authentication, request buffers and the HTTP side of
// the socket mailbox. Composition supplies immutable trusted assets/origin.
// No credential persistence, direct transport, or automatic write retries.
class EspAdminHandler final : public HttpsRequestHandler {
public:
  EspAdminHandler(const HealthRequestGate& gate, const RuntimeWifiProvisioningTask& wifi,
                  LocalSessionCrypto& crypto, SessionAdmissionMailbox& sessions,
                  SocketHttpMailbox& sockets, const CycleSnapshotMailbox& status,
                  std::string_view origin, const NativeAdminAsset* assets,
                  std::size_t asset_count) noexcept
      : gate_(gate), wifi_(wifi), crypto_(crypto), auth_(crypto), sessions_(sessions),
        sockets_(sockets), status_(status), origin_(origin), assets_(assets),
        asset_count_(asset_count) {}

  bool knownAsset(std::string_view target) const noexcept override;
  esp_err_t serve(ProtectedRoute route, httpd_req_t& request,
                  std::uint64_t service) noexcept override;

private:
  LoginObservation observe(std::uint64_t service) const noexcept;
  const NativeAdminAsset* findAsset(std::string_view target) const noexcept;
  bool sameOrigin(httpd_req_t& request) const noexcept;
  bool authorize(httpd_req_t& request, std::uint64_t service) noexcept;
  bool readBody(httpd_req_t& request, std::uint64_t service) noexcept;
  esp_err_t login(httpd_req_t& request, std::uint64_t service) noexcept;
  esp_err_t socketRequest(httpd_req_t& request, bool post, std::uint64_t service) noexcept;

  const HealthRequestGate& gate_;
  const RuntimeWifiProvisioningTask& wifi_;
  LocalSessionCrypto& crypto_;
  LocalSessionOwner<LocalSessionCrypto> auth_;
  SessionAdmissionMailbox& sessions_;
  SocketHttpMailbox& sockets_;
  const CycleSnapshotMailbox& status_;
  const std::string_view origin_;
  const NativeAdminAsset* const assets_;
  const std::size_t asset_count_;
  std::array<char, SocketApi::kBodyBytes> body_{};
  std::array<char, SocketApi::kResponseBytes> response_{};
};

} // namespace growbox::app::climate_io::runtime::admin
