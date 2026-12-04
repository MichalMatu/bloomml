#include "climate/runtime/admin/EspHealthServer.h"

namespace growbox::app::climate_io::runtime::admin {

ServerStartResult EspHealthServer::start() noexcept {
  if (handle_ != nullptr)
    return ServerStartResult::Uncertain;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 2;
  config.max_uri_handlers = 1;
  config.backlog_conn = 2;
  config.max_resp_headers = 4;
  config.recv_wait_timeout = 2;
  config.send_wait_timeout = 2;
  config.max_req_hdr_len = 512;
  config.max_uri_len = 64;
  config.lru_purge_enable = false;
  config.keep_alive_enable = false;
  if (httpd_start(&handle_, &config) != ESP_OK)
    return handle_ == nullptr ? ServerStartResult::Absent : ServerStartResult::Uncertain;

  httpd_uri_t route{};
  route.uri = "/healthz";
  route.method = HTTP_GET;
  route.handler = health;
  route.user_ctx = this;
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  return ServerStartResult::Started;
}

bool EspHealthServer::stop() noexcept {
  if (handle_ == nullptr)
    return true;
  if (httpd_stop(handle_) != ESP_OK)
    return false;
  handle_ = nullptr;
  return true;
}

esp_err_t EspHealthServer::health(httpd_req_t* request) noexcept {
  if (request == nullptr || request->user_ctx == nullptr || request->method != HTTP_GET ||
      request->content_len != 0U)
    return ESP_FAIL;
  const auto& self = *static_cast<const EspHealthServer*>(request->user_ctx);
  const auto read = [&self] { return self.wifi_.readiness(); };
  // SDK dispatch matches only the URL path. Check the original full target.
  if (self.gate_.classify(read, "GET", request->uri) != HealthRoute::Liveness)
    return ESP_FAIL;
  if (httpd_resp_set_type(request, "application/json") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK ||
      httpd_resp_set_hdr(request, "Connection", "close") != ESP_OK)
    return ESP_FAIL;
  if (self.gate_.classify(read, "GET", request->uri) != HealthRoute::Liveness)
    return ESP_FAIL;
  // Close the socket after the tiny fixed response, even on a successful send.
  (void)httpd_resp_send(request, kLivenessBody.data(), kLivenessBody.size());
  return ESP_FAIL;
}

} // namespace growbox::app::climate_io::runtime::admin
