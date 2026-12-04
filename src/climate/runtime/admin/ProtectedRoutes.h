#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class ProtectedRoute : std::uint8_t {
  Reject,
  Login,
  Logout,
  Status,
  Asset,
  SocketsRead,
  SocketsCommand
};

// Offline request classification. The native adapter must supply raw targets,
// its actual TLS state, and an exact match against the embedded asset table.
// No normalization, filesystem lookup, wildcard RPC or direct physical calls.
constexpr ProtectedRoute classifyProtectedRoute(bool admitted_tls, std::string_view method,
                                                std::string_view target, bool known_asset,
                                                std::size_t body_size) noexcept {
  if (!admitted_tls)
    return ProtectedRoute::Reject;
  if (method == "POST" && target == "/api/v1/login" && body_size >= 16U && body_size <= 64U)
    return ProtectedRoute::Login;
  if (method == "POST" && target == "/api/v1/sockets" && body_size > 0U && body_size <= 512U)
    return ProtectedRoute::SocketsCommand;
  if (body_size != 0U)
    return ProtectedRoute::Reject;
  if (method == "POST" && target == "/api/v1/logout")
    return ProtectedRoute::Logout;
  if (method != "GET")
    return ProtectedRoute::Reject;
  if (target == "/api/v1/sockets")
    return ProtectedRoute::SocketsRead;
  if (target == "/api/v1/status")
    return ProtectedRoute::Status;
  if (known_asset &&
      (target == "/" || target == "/native-admin.html" || target.substr(0U, 8U) == "/assets/"))
    return ProtectedRoute::Asset;
  return ProtectedRoute::Reject;
}

// Exact same-origin comparison against the provisioned HTTPS origin.
// The configured origin must itself be validated during commissioning.
// Never derive the expected origin from untrusted Host/forwarding headers.
constexpr bool matchingAdminOrigin(std::string_view expected, std::string_view actual) noexcept {
  return expected.size() > 8U && expected.substr(0U, 8U) == "https://" && expected == actual;
}

} // namespace growbox::app::climate_io::runtime::admin
