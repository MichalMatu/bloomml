#include "climate/runtime/admin/ProtectedRoutes.h"
#include "climate/runtime/admin/SessionCookie.h"

#include <cassert>

using namespace growbox::app::climate_io::runtime::admin;

int main() {
  using R = ProtectedRoute;
  LocalSessionToken token{}, decoded{};
  token.fill(0xabU);
  const auto cookie = encodeSessionCookie(token);
  const auto header = std::string_view(cookie.data());
  const auto value = header.substr(0U, header.find(';'));
  assert(decodeSessionCookie(value, decoded) && decoded == token);
  assert(!decodeSessionCookie("__Host-bloomml=short", decoded));
  assert(!decodeSessionCookie("__Host-bloomml", decoded));
  assert(!decodeSessionCookie("unrelated=123", decoded));
  assert(header.find("HttpOnly") != std::string_view::npos);
  assert(header.find("SameSite=Strict") != std::string_view::npos);
  assert(classifyProtectedRoute(false, "GET", "/api/v1/status", false, 0) == R::Reject);
  assert(classifyProtectedRoute(true, "GET", "/api/v1/status", false, 0) == R::Status);
  assert(classifyProtectedRoute(true, "GET", "/api/v1/sockets", false, 0) == R::SocketsRead);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/sockets", false, 512) == R::SocketsCommand);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/sockets", false, 513) == R::Reject);
  assert(classifyProtectedRoute(false, "POST", "/api/v1/sockets", false, 32) == R::Reject);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/login", false, 16) == R::Login);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/login", false, 64) == R::Login);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/login", false, 15) == R::Reject);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/login", false, 65) == R::Reject);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/logout", false, 0) == R::Logout);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/logout", false, 1) == R::Reject);
  assert(classifyProtectedRoute(true, "GET", "/api/v1/status", false, 1) == R::Reject);
  assert(classifyProtectedRoute(true, "GET", "/", true, 0) == R::Asset);
  assert(classifyProtectedRoute(true, "GET", "/assets/app.js", true, 0) == R::Asset);
  assert(classifyProtectedRoute(true, "GET", "/assets/app.js", false, 0) == R::Reject);
  assert(classifyProtectedRoute(true, "GET", "/api/v1/status?x=1", false, 0) == R::Reject);
  assert(classifyProtectedRoute(true, "POST", "/rpc", true, 16) == R::Reject);
  assert(classifyProtectedRoute(true, "POST", "/api/v1/output", true, 16) == R::Reject);
  assert(classifyProtectedRoute(true, "OPTIONS", "/api/v1/status", false, 0) == R::Reject);
  assert(classifyProtectedRoute(true, "GET", "/healthz", false, 0) == R::Reject);
  assert(matchingAdminOrigin("https://controller.local", "https://controller.local"));
  assert(!matchingAdminOrigin("https://controller.local", "http://controller.local"));
  assert(!matchingAdminOrigin("https://controller.local", "https://other.local"));
  assert(!matchingAdminOrigin("https://controller.local", ""));
  assert(!matchingAdminOrigin("", ""));
}
