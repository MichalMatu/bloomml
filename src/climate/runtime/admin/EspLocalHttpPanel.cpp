#include "climate/runtime/admin/EspLocalHttpPanel.h"

#include <cstdio>
#include <esp_log.h>
#include <esp_timer.h>

namespace growbox::app::climate_io::runtime::admin {
namespace {
constexpr char kTag[] = "local_http";
std::uint64_t nowMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}
} // namespace

bool EspLocalHttpPanel::begin() noexcept {
  if (task_)
    return false;
  assets_ = bloomml_native_admin_assets(count_);
  if (!assets_ || count_ == 0U || count_ > 32U || !findAsset("/"))
    return false;
  return xTaskCreate(entry, "local_http", 4096U, this, tskIDLE_PRIORITY + 1U, &task_) == pdPASS;
}

void EspLocalHttpPanel::entry(void* context) noexcept {
  auto& self = *static_cast<EspLocalHttpPanel*>(context);
  for (;;) {
    self.owner_.service([] { return true; }, [&] { return self.wifi_.readiness(); }, self);
    const auto ticks = pdMS_TO_TICKS(250U);
    vTaskDelay(ticks ? ticks : 1U);
  }
}

ServerStartResult EspLocalHttpPanel::start() noexcept {
  if (handle_)
    return ServerStartResult::Uncertain;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;
  config.stack_size = 8192;
  config.max_open_sockets = 3;
  config.max_uri_handlers = 1;
  config.backlog_conn = 3;
  config.recv_wait_timeout = 2;
  config.send_wait_timeout = 2;
  config.max_req_hdr_len = 2048;
  config.max_uri_len = 128;
  config.uri_match_fn = httpd_uri_match_wildcard;
  config.lru_purge_enable = false;
  config.keep_alive_enable = false;
  if (httpd_start(&handle_, &config) != ESP_OK)
    return handle_ ? ServerStartResult::Uncertain : ServerStartResult::Absent;
  httpd_uri_t route{};
  route.uri = "/*";
  route.method = HTTP_GET;
  route.handler = dispatch;
  route.user_ctx = this;
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  const auto ip = wifi_.readiness().ipv4;
  ESP_LOGI(kTag, "Panel: http://%u.%u.%u.%u/", ip[0], ip[1], ip[2], ip[3]);
  return ServerStartResult::Started;
}

bool EspLocalHttpPanel::stop() noexcept {
  if (!handle_)
    return true;
  if (httpd_stop(handle_) != ESP_OK)
    return false;
  handle_ = nullptr;
  return true;
}

bool EspLocalHttpPanel::hostMatches(httpd_req_t& request) const noexcept {
  const auto ip = wifi_.readiness();
  if (!ip.ready)
    return false;
  char host[32]{};
  const auto len = httpd_req_get_hdr_value_len(&request, "Host");
  if (len == 0U || len >= sizeof(host) ||
      httpd_req_get_hdr_value_str(&request, "Host", host, sizeof(host)) != ESP_OK)
    return false;
  char expected[24]{};
  const auto size = std::snprintf(expected, sizeof(expected), "%u.%u.%u.%u", ip.ipv4[0], ip.ipv4[1],
                                  ip.ipv4[2], ip.ipv4[3]);
  if (size <= 0 || static_cast<std::size_t>(size) >= sizeof(expected))
    return false;
  const std::string_view actual(host, len);
  const std::string_view address(expected, static_cast<std::size_t>(size));
  return actual == address ||
         (actual.size() == address.size() + 3U && actual.substr(0, address.size()) == address &&
          actual.substr(address.size()) == ":80");
}

const NativeAdminAsset* EspLocalHttpPanel::findAsset(std::string_view target) const noexcept {
  if (target == "/")
    target = "/native-admin.html";
  if (!assets_ || count_ > 32U)
    return nullptr;
  for (std::size_t i = 0; i < count_; ++i) {
    const auto& a = assets_[i];
    if (a.target == target && a.data && a.content_type && a.size && a.size <= 256U * 1024U)
      return &a;
  }
  return nullptr;
}

esp_err_t EspLocalHttpPanel::dispatch(httpd_req_t* request) noexcept {
  if (!request || !request->user_ctx || request->method != HTTP_GET || request->content_len != 0U)
    return ESP_FAIL;
  auto& self = *static_cast<EspLocalHttpPanel*>(request->user_ctx);
  const auto admitted = [&] {
    return self.owner_.healthGate().admission([&] { return self.wifi_.readiness(); });
  };
  const auto service = admitted();
  if (service == 0U || !self.hostMatches(*request))
    return ESP_FAIL;
  if (httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK ||
      httpd_resp_set_hdr(request, "Connection", "close") != ESP_OK)
    return ESP_FAIL;
  const std::string_view target(request->uri);
  if (target == "/api/v1/status") {
    const auto result =
        readNativeStatus(self.status_, nowMs, 5000U, self.response_.data(), self.response_.size());
    if (admitted() != service)
      return ESP_FAIL;
    if (result.result != StatusReadResult::Ready) {
      if (httpd_resp_set_status(request, "503 Service Unavailable") == ESP_OK)
        (void)httpd_resp_sendstr(request, "Status unavailable");
    } else if (httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, self.response_.data(), result.size);
  } else if (const auto* asset = self.findAsset(target)) {
    if (httpd_resp_set_type(request, asset->content_type) != ESP_OK)
      return ESP_FAIL;
    if (asset->content_encoding &&
        httpd_resp_set_hdr(request, "Content-Encoding", asset->content_encoding) != ESP_OK)
      return ESP_FAIL;
    if (admitted() == service)
      (void)httpd_resp_send(request, asset->data, asset->size);
  } else {
    (void)httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "Not found");
  }
  return ESP_FAIL;
}

} // namespace growbox::app::climate_io::runtime::admin
