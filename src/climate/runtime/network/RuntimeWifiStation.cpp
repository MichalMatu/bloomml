#include "climate/runtime/network/RuntimeWifiStation.h"

#include <cstring>
#include <esp_netif.h>
#include <esp_wifi.h>

namespace growbox::app::climate_io::runtime {
namespace {
// Volatile clearing avoids optimizing away the temporary credential wipe.
void wipe(void* memory, std::size_t size) noexcept {
  auto* bytes = static_cast<volatile std::uint8_t*>(memory);
  while (size--)
    *bytes++ = 0U;
}
} // namespace

bool RuntimeWifiStation::begin(const RuntimeWifiConfig& config) noexcept {
  if (attempted_ || !validRuntimeWifiConfig(config))
    return false;
  attempted_ = true;
  // Do not silently adopt another component's default event loop.
  if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK)
    return false;
  if (!esp_netif_create_default_wifi_sta())
    return false;
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;
  if (esp_wifi_init(&init) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
      esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK)
    return false;
  wifi_config_t station{};
  std::memcpy(station.sta.ssid, config.ssid.data(), config.ssid_length);
  std::memcpy(station.sta.password, config.password.data(), config.password_length);
  station.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  station.sta.pmf_cfg.capable = true;
  station.sta.pmf_cfg.required = false;
  const auto status = esp_wifi_set_config(WIFI_IF_STA, &station);
  wipe(&station, sizeof(station));
  if (status != ESP_OK)
    return false;
  if (esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, this,
                                          &wifi_handler_) != ESP_OK ||
      esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, onEvent, this,
                                          &ip_handler_) != ESP_OK)
    return false;
  if (esp_wifi_start() != ESP_OK)
    return false;
  if (esp_wifi_connect() != ESP_OK) {
    (void)esp_wifi_stop();
    return false;
  }
  started_ = true;
  return true;
}

void RuntimeWifiStation::onEvent(void* context, esp_event_base_t base, std::int32_t id,
                                 void* event_data) noexcept {
  auto& self = *static_cast<RuntimeWifiStation*>(context);
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    const auto* event = static_cast<const ip_event_got_ip_t*>(event_data);
    std::array<std::uint8_t, 4U> ip{};
    if (event)
      std::memcpy(ip.data(), &event->ip_info.ip.addr, ip.size());
    self.readiness_.observe(event && event->ip_info.ip.addr != 0U, ip);
  }
  if ((base == WIFI_EVENT && (id == WIFI_EVENT_STA_DISCONNECTED || id == WIFI_EVENT_STA_STOP)) ||
      (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP))
    self.readiness_.observe(false);
}

} // namespace growbox::app::climate_io::runtime
