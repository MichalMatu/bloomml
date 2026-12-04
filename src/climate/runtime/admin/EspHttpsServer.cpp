#include "climate/runtime/admin/EspHttpsServer.h"
#include "climate/runtime/admin/NativeAdminOrigin.h"

#include <cstring>
#include <esp_random.h>
#include <mbedtls/asn1.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>

namespace growbox::app::climate_io::runtime::admin {
namespace {

int radioEntropy(void*, unsigned char* output, std::size_t size) noexcept {
  esp_fill_random(output, size);
  return 0;
}

// Called only by the dedicated server task after Wi-Fi and confirmed SDK
// wall time admission. Browser trust installation is separately operator-owned.
bool validServerIdentity(HttpsIdentity identity, std::string_view origin) noexcept {
  std::array<std::uint8_t, 4U> ip{};
  if (!parseNativeAdminOrigin(origin, ip) || !identity.certificate || !identity.certificate_size ||
      identity.certificate_size > 4096U || !identity.private_key || !identity.private_key_size ||
      identity.private_key_size > 2048U)
    return false;
  mbedtls_x509_crt certificate;
  mbedtls_pk_context key;
  mbedtls_x509_crt_init(&certificate);
  mbedtls_pk_init(&key);
  bool valid = mbedtls_x509_crt_parse_der(&certificate, identity.certificate,
                                          identity.certificate_size) == 0 &&
               !mbedtls_x509_time_is_past(&certificate.valid_to) &&
               !mbedtls_x509_time_is_future(&certificate.valid_from);
  bool matching_ip = false;
  if (valid) {
    for (const auto* san = &certificate.subject_alt_names; san && san->buf.p; san = san->next) {
      if (san->buf.tag == (MBEDTLS_ASN1_CONTEXT_SPECIFIC | MBEDTLS_X509_SAN_IP_ADDRESS) &&
          san->buf.len == ip.size() && std::memcmp(san->buf.p, ip.data(), ip.size()) == 0)
        matching_ip = true;
    }
  }
  valid = valid && matching_ip &&
          mbedtls_pk_parse_key(&key, identity.private_key, identity.private_key_size, nullptr, 0,
                               radioEntropy, nullptr) == 0 &&
          mbedtls_pk_check_pair(&certificate.pk, &key, radioEntropy, nullptr) == 0;
  mbedtls_pk_free(&key);
  mbedtls_x509_crt_free(&certificate);
  return valid;
}

} // namespace

bool EspHttpsServer::matchesStation() const noexcept {
  std::array<std::uint8_t, 4U> expected{};
  const auto station = wifi_.readiness();
  return station.ready && parseNativeAdminOrigin(origin_, expected) && station.ipv4 == expected;
}

ServerStartResult EspHttpsServer::start() noexcept {
  if (handle_ != nullptr)
    return ServerStartResult::Uncertain;
  if (!matchesStation() || !validServerIdentity(identity_, origin_) || !matchesStation())
    return ServerStartResult::Absent;
  httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
  config.transport_mode = HTTPD_SSL_TRANSPORT_SECURE;
  config.servercert = identity_.certificate;
  config.servercert_len = identity_.certificate_size;
  config.prvtkey_pem = identity_.private_key;
  config.prvtkey_len = identity_.private_key_size;
  config.httpd.max_open_sockets = 2;
  config.httpd.max_uri_handlers = 2;
  config.httpd.backlog_conn = 2;
  config.httpd.max_resp_headers = 8;
  config.httpd.recv_wait_timeout = 2;
  config.httpd.send_wait_timeout = 2;
  config.httpd.max_req_hdr_len = 2048;
  config.httpd.max_uri_len = 128;
  config.httpd.lru_purge_enable = false;
  config.httpd.keep_alive_enable = false;
  config.httpd.uri_match_fn = httpd_uri_match_wildcard;
  if (httpd_ssl_start(&handle_, &config) != ESP_OK)
    return handle_ == nullptr ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  for (const auto method : {HTTP_GET, HTTP_POST}) {
    httpd_uri_t route{};
    route.uri = "/*";
    route.method = method;
    route.handler = dispatch;
    route.user_ctx = this;
    if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
      return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  }
  return ServerStartResult::Started;
}

bool EspHttpsServer::stop() noexcept {
  if (handle_ == nullptr)
    return true;
  if (httpd_ssl_stop(handle_) != ESP_OK)
    return false;
  handle_ = nullptr;
  return true;
}

esp_err_t EspHttpsServer::dispatch(httpd_req_t* request) noexcept {
  if (!request || !request->user_ctx)
    return ESP_FAIL;
  auto& self = *static_cast<EspHttpsServer*>(request->user_ctx);
  const auto admitted = self.admission();
  if (admitted == 0U || request->handle != self.handle_)
    return ESP_FAIL;
  const std::string_view method = request->method == HTTP_GET    ? "GET"
                                  : request->method == HTTP_POST ? "POST"
                                                                 : "";
  const std::string_view target = request->uri;
  const auto route = classifyProtectedRoute(true, method, target, self.handler_.knownAsset(target),
                                            request->content_len);
  if (route == ProtectedRoute::Reject || self.admission() != admitted)
    return ESP_FAIL;
  if (httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK ||
      httpd_resp_set_hdr(request, "Connection", "close") != ESP_OK)
    return ESP_FAIL;
  if (self.admission() != admitted)
    return ESP_FAIL;
  (void)self.handler_.serve(route, *request, admitted);
  return ESP_FAIL;
}

} // namespace growbox::app::climate_io::runtime::admin
