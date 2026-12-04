#include "climate/runtime/admin/EspAdminHandler.h"
#include "climate/runtime/admin/SessionCookie.h"

#include <esp_timer.h>
#include <freertos/task.h>
#include <mbedtls/platform_util.h>

namespace growbox::app::climate_io::runtime::admin {
namespace {
constexpr std::uint64_t kRequestMs = 3000U;
constexpr std::uint64_t kStatusMaxAgeMs = 5000U;

std::uint64_t nowMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}

esp_err_t reply(httpd_req_t& request, const char* status, const char* body,
                std::size_t size) noexcept {
  if (httpd_resp_set_status(&request, status) != ESP_OK ||
      httpd_resp_set_type(&request, "application/json") != ESP_OK)
    return ESP_FAIL;
  return httpd_resp_send(&request, body, size);
}

esp_err_t failure(httpd_req_t& request, const char* status) noexcept {
  constexpr char body[] = R"({"ok":false})";
  return reply(request, status, body, sizeof(body) - 1U);
}
} // namespace

LoginObservation EspAdminHandler::observe(std::uint64_t service) const noexcept {
  const auto admitted = gate_.admission([this] { return wifi_.readiness(); });
  return {nowMs(), admitted == service ? admitted : 0U};
}

const NativeAdminAsset* EspAdminHandler::findAsset(std::string_view target) const noexcept {
  if (target == "/")
    target = "/native-admin.html";
  if (!assets_ || asset_count_ > 32U)
    return nullptr;
  for (std::size_t i = 0U; i < asset_count_; ++i)
    if (assets_[i].target == target && assets_[i].content_type && assets_[i].data &&
        assets_[i].size != 0U && assets_[i].size <= 256U * 1024U)
      return &assets_[i];
  return nullptr;
}

bool EspAdminHandler::knownAsset(std::string_view target) const noexcept {
  return findAsset(target) != nullptr;
}

bool EspAdminHandler::sameOrigin(httpd_req_t& request) const noexcept {
  std::array<char, 256U> header{};
  const auto size = httpd_req_get_hdr_value_len(&request, "Origin");
  return size != 0U && size < header.size() &&
         httpd_req_get_hdr_value_str(&request, "Origin", header.data(), header.size()) == ESP_OK &&
         matchingAdminOrigin(origin_, {header.data(), size});
}

bool EspAdminHandler::authorize(httpd_req_t& request, std::uint64_t service) noexcept {
  std::array<char, 512U> cookie{};
  LocalSessionToken token{};
  const auto size = httpd_req_get_hdr_value_len(&request, "Cookie");
  const auto read = [&] { return observe(service); };
  const bool valid =
      size != 0U && size < cookie.size() &&
      httpd_req_get_hdr_value_str(&request, "Cookie", cookie.data(), cookie.size()) == ESP_OK &&
      decodeSessionCookie({cookie.data(), size}, token) && auth_.authorize(token, read);
  crypto_.clear(token);
  mbedtls_platform_zeroize(cookie.data(), cookie.size());
  sessions_.publish(auth_.sessionAdmission(read()));
  return valid && read().admission != 0U;
}

bool EspAdminHandler::readBody(httpd_req_t& request, std::uint64_t service) noexcept {
  if (request.content_len > body_.size())
    return false;
  const auto deadline = nowMs() + kRequestMs;
  std::size_t received = 0U;
  while (received < request.content_len) {
    if (nowMs() >= deadline || observe(service).admission == 0U)
      return false;
    const auto size =
        httpd_req_recv(&request, body_.data() + received, request.content_len - received);
    if (size <= 0)
      return false;
    received += static_cast<std::size_t>(size);
  }
  return nowMs() < deadline && observe(service).admission != 0U;
}

esp_err_t EspAdminHandler::login(httpd_req_t& request, std::uint64_t service) noexcept {
  LocalSessionToken token{};
  const auto read = [&] { return observe(service); };
  const bool valid = readBody(request, service) &&
                     auth_.login({body_.data(), request.content_len}, read, token);
  mbedtls_platform_zeroize(body_.data(), body_.size());
  sessions_.publish(auth_.sessionAdmission(read()));
  esp_err_t sent = ESP_FAIL;
  if (valid && read().admission != 0U) {
    auto cookie = encodeSessionCookie(token);
    if (httpd_resp_set_hdr(&request, "Set-Cookie", cookie.data()) == ESP_OK) {
      constexpr char ok[] = R"({"ok":true})";
      sent = reply(request, "200 OK", ok, sizeof(ok) - 1U);
    }
    mbedtls_platform_zeroize(cookie.data(), cookie.size());
    if (sent != ESP_OK) {
      auth_.revoke();
      sessions_.publish({});
    }
  } else {
    sent = failure(request, "401 Unauthorized");
  }
  crypto_.clear(token);
  return sent;
}

esp_err_t EspAdminHandler::socketRequest(httpd_req_t& request, bool post,
                                         std::uint64_t service) noexcept {
  // Any prior timed-out request must finish draining before a new submission.
  (void)sockets_.cancelQueued();
  (void)sockets_.discardDone();
  if (post && !readBody(request, service))
    return failure(request, "400 Bad Request");
  const auto observation = observe(service);
  const auto grant = auth_.sessionAdmission(observation);
  sessions_.publish(grant);
  const auto deadline = observation.now_ms + kRequestMs;
  const std::string_view body = post ? std::string_view(body_.data(), request.content_len)
                                     : std::string_view{};
  if (!sockets_.submit(post, body, grant.epoch, observation.now_ms, deadline))
    return failure(request, "503 Service Unavailable");
  while (true) {
    const auto current = observe(service);
    const auto live = auth_.sessionAdmission(current);
    sessions_.publish(live);
    SocketApiResult result{};
    const auto state =
        sockets_.collect(live.epoch, current.now_ms, response_.data(), response_.size(), result);
    if (state == SocketHttpResult::Ready && live.epoch == grant.epoch) {
      if (observe(service).admission == 0U)
        return ESP_FAIL;
      if (result == SocketApiResult::Ok || result == SocketApiResult::Accepted) {
        const auto* status = result == SocketApiResult::Ok ? "200 OK" : "202 Accepted";
        return reply(request, status, response_.data(), std::char_traits<char>::length(response_.data()));
      }
      if (result == SocketApiResult::Invalid)
        return failure(request, "400 Bad Request");
      if (result == SocketApiResult::Busy || result == SocketApiResult::NotReady)
        return failure(request, "409 Conflict");
      return failure(request, "503 Service Unavailable");
    }
    if (state != SocketHttpResult::Pending || live.epoch != grant.epoch ||
        current.now_ms >= deadline) {
      (void)sockets_.cancelQueued();
      (void)sockets_.discardDone();
      return failure(request, "503 Service Unavailable");
    }
    vTaskDelay(pdMS_TO_TICKS(20U) > 0U ? pdMS_TO_TICKS(20U) : 1U);
  }
}

esp_err_t EspAdminHandler::serve(ProtectedRoute route, httpd_req_t& request,
                                  std::uint64_t service) noexcept {
  if (observe(service).admission == 0U)
    return ESP_FAIL;
  // Public immutable app shell only; all device data and commands require login.
  if (route == ProtectedRoute::Asset) {
    const auto* asset = findAsset(request.uri);
    if (!asset || httpd_resp_set_type(&request, asset->content_type) != ESP_OK)
      return ESP_FAIL;
    if (asset->content_encoding &&
        httpd_resp_set_hdr(&request, "Content-Encoding", asset->content_encoding) != ESP_OK)
      return ESP_FAIL;
    if (observe(service).admission == 0U)
      return ESP_FAIL;
    return httpd_resp_send(&request, asset->data, asset->size);
  }
  if (request.method == HTTP_POST && !sameOrigin(request))
    return failure(request, "403 Forbidden");
  if (route == ProtectedRoute::Login)
    return login(request, service);
  if (!authorize(request, service))
    return failure(request, "401 Unauthorized");
  if (route == ProtectedRoute::Logout) {
    auth_.revoke();
    sessions_.publish({});
    if (httpd_resp_set_hdr(&request, "Set-Cookie", kExpiredSessionCookie) != ESP_OK)
      return ESP_FAIL;
    constexpr char ok[] = R"({"ok":true})";
    return reply(request, "200 OK", ok, sizeof(ok) - 1U);
  }
  if (route == ProtectedRoute::SocketsRead || route == ProtectedRoute::SocketsCommand)
    return socketRequest(request, route == ProtectedRoute::SocketsCommand, service);
  if (route == ProtectedRoute::Status) {
    const auto result =
        readNativeStatus(status_, nowMs, kStatusMaxAgeMs, response_.data(), response_.size());
    const auto grant = auth_.sessionAdmission(observe(service));
    sessions_.publish(grant);
    if (result.result != StatusReadResult::Ready || grant.epoch == 0U)
      return failure(request, "503 Service Unavailable");
    return reply(request, "200 OK", response_.data(), result.size);
  }
  return ESP_FAIL;
}

} // namespace growbox::app::climate_io::runtime::admin
