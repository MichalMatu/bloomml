#include "climate/runtime/network/ShellyReadOnlyHttp.h"

#include <cstdio>
#include <cstring>
#include <esp_http_client.h>

namespace growbox::app::climate_io::runtime {
namespace {
struct ResponseBuffer {
  char* data{};
  std::size_t capacity{};
  std::size_t size{};
  bool overflow{};
};

esp_err_t onHttpEvent(esp_http_client_event_t* event) noexcept {
  if (!event || !event->user_data)
    return ESP_FAIL;
  auto& buffer = *static_cast<ResponseBuffer*>(event->user_data);
  if (event->event_id != HTTP_EVENT_ON_DATA)
    return ESP_OK;
  if (event->data_len < 0 ||
      static_cast<std::size_t>(event->data_len) > buffer.capacity - buffer.size ||
      (event->data_len != 0 && !event->data)) {
    buffer.overflow = true;
    return ESP_FAIL;
  }
  if (event->data_len != 0) {
    std::memcpy(buffer.data + buffer.size, event->data, static_cast<std::size_t>(event->data_len));
    buffer.size += static_cast<std::size_t>(event->data_len);
  }
  return ESP_OK;
}
} // namespace

bool ShellyReadOnlyHttp::exchange(const output::ShellyRpcRequest& request,
                                  output::ShellyRpcResponse& response) noexcept {
  response = {};
  // Hard read-only boundary, independent of any upstream actuator flag.
  if (!validShellyReadOnlyLocation(location_) ||
      !output::sameShellyChannel(request.target, location_.channel) ||
      (request.method != output::ShellyRpcMethod::GetDeviceInfo &&
       request.method != output::ShellyRpcMethod::GetStatus))
    return false;

  char payload[256]{};
  if (!output::encodeShellyRpc(request, payload, sizeof(payload)))
    return false;
  const auto& ip = location_.ipv4;
  char url[48]{};
  const int length = std::snprintf(url, sizeof(url), "http://%u.%u.%u.%u/rpc",
                                   static_cast<unsigned>(ip[0]), static_cast<unsigned>(ip[1]),
                                   static_cast<unsigned>(ip[2]), static_cast<unsigned>(ip[3]));
  if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(url))
    return false;

  ResponseBuffer buffer{body_.data(), body_.size()};
  esp_http_client_config_t config{};
  config.url = url;
  config.method = HTTP_METHOD_POST;
  config.timeout_ms = 1000;
  config.disable_auto_redirect = true;
  config.max_authorization_retries = -1;
  config.keep_alive_enable = false;
  config.event_handler = onHttpEvent;
  config.user_data = &buffer;
  const esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client)
    return false;

  const bool ok =
      esp_http_client_set_header(client, "Content-Type", "application/json") == ESP_OK &&
      esp_http_client_set_header(client, "Accept", "application/json") == ESP_OK &&
      esp_http_client_set_post_field(client, payload, static_cast<int>(std::strlen(payload))) ==
          ESP_OK &&
      esp_http_client_perform(client) == ESP_OK && esp_http_client_get_status_code(client) == 200 &&
      esp_http_client_is_complete_data_received(client) && !buffer.overflow;
  const esp_err_t cleanup = esp_http_client_cleanup(client);
  if (!ok || cleanup != ESP_OK)
    return false;
  return output::decodeShellyRpc(request, body_.data(), buffer.size, response);
}

} // namespace growbox::app::climate_io::runtime
