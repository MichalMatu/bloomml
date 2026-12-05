#include "climate/runtime/network/RuntimeWifiStation.h"

#include <cstring>
#include <esp_netif.h>
#include <esp_wifi.h>
#ifdef BLOOMML_LOCAL_HTTP
#include <cstdio>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace growbox::app::climate_io::runtime {
namespace {
// Volatile clearing avoids optimizing away the temporary credential wipe.
void wipe(void* memory, std::size_t size) noexcept {
  auto* bytes = static_cast<volatile std::uint8_t*>(memory);
  while (size--)
    *bytes++ = 0U;
}
} // namespace

bool RuntimeWifiStation::initialize(bool with_ap) noexcept {
  if (attempted_)
    return false;
  attempted_ = true;
  if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK ||
      !esp_netif_create_default_wifi_sta())
    return false;
#ifdef BLOOMML_LOCAL_HTTP
  if (with_ap) {
    ap_netif_ = esp_netif_create_default_wifi_ap();
    if (!ap_netif_)
      return false;
  }
#else
  if (with_ap)
    return false;
#endif
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;
  if (esp_wifi_init(&init) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK)
    return false;
  initialized_ = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, this,
                                                     &wifi_handler_) == ESP_OK &&
                 esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, onEvent, this,
                                                     &ip_handler_) == ESP_OK;
  return initialized_;
}

bool RuntimeWifiStation::configureStation(const RuntimeWifiConfig& config) noexcept {
  if (!validRuntimeWifiConfig(config))
    return false;
  wifi_config_t station{};
  std::memcpy(station.sta.ssid, config.ssid.data(), config.ssid_length);
  std::memcpy(station.sta.password, config.password.data(), config.password_length);
  station.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  station.sta.pmf_cfg.capable = true;
  station.sta.pmf_cfg.required = false;
  const auto status = esp_wifi_set_config(WIFI_IF_STA, &station);
  wipe(&station, sizeof(station));
  return status == ESP_OK;
}

bool RuntimeWifiStation::startDriver() noexcept {
  if (esp_wifi_start() != ESP_OK)
    return false;
  started_ = true;
  return true;
}

bool RuntimeWifiStation::begin(const RuntimeWifiConfig& config) noexcept {
  if (!validRuntimeWifiConfig(config) || !initialize(false) ||
      esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || !configureStation(config) || !startDriver())
    return false;
  if (esp_wifi_connect() != ESP_OK) {
    (void)esp_wifi_stop();
    started_ = false;
    return false;
  }
  return true;
}

#ifdef BLOOMML_LOCAL_HTTP
bool RuntimeWifiStation::configureAp(const RuntimeWifiConfig& config) noexcept {
  if (!validLocalSetupAp(config))
    return false;
  wifi_config_t ap{};
  std::memcpy(ap.ap.ssid, config.ssid.data(), config.ssid_length);
  ap.ap.ssid_len = static_cast<std::uint8_t>(config.ssid_length);
  std::memcpy(ap.ap.password, config.password.data(), config.password_length);
  ap.ap.channel = 1U;
  ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
  ap.ap.max_connection = 2U;
  ap.ap.pmf_cfg.capable = true;
  const auto status = esp_wifi_set_config(WIFI_IF_AP, &ap);
  wipe(&ap, sizeof(ap));
  return status == ESP_OK;
}

void RuntimeWifiStation::observeAp(bool active) noexcept {
  esp_netif_ip_info_t info{};
  std::array<std::uint8_t, 4U> address{};
  const bool ready = active && ap_netif_ && esp_netif_get_ip_info(ap_netif_, &info) == ESP_OK &&
                     info.ip.addr != 0U;
  if (ready)
    std::memcpy(address.data(), &info.ip.addr, address.size());
  ap_readiness_.observe(ready, address);
}

bool RuntimeWifiStation::generateLocalSetupAp(RuntimeWifiConfig& config) noexcept {
  wipe(&config, sizeof(config));
  // Start an unassociated STA only to enable RF entropy; no open AP and
  // no association attempt. ESP-IDF 5.5 ESP32-S3 RNG requires active RF.
  if (!initialize(true) || esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || !startDriver())
    return false;
  std::array<std::uint8_t, 12U> random{};
  std::array<std::uint8_t, 6U> mac{};
  esp_fill_random(random.data(), random.size());
  const bool mac_ok = esp_wifi_get_mac(WIFI_IF_STA, mac.data()) == ESP_OK;
  const bool stopped = esp_wifi_stop() == ESP_OK;
  started_ = !stopped;
  if (!mac_ok || !stopped) {
    wipe(random.data(), random.size());
    return false;
  }
  char ssid[24]{};
  const auto length =
      std::snprintf(ssid, sizeof(ssid), "BloomML-%02X%02X%02X", static_cast<unsigned>(mac[3]),
                    static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));
  constexpr char hex[] = "0123456789ABCDEF";
  if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(ssid)) {
    wipe(random.data(), random.size());
    return false;
  }
  config.ssid_length = static_cast<std::size_t>(length);
  std::memcpy(config.ssid.data(), ssid, config.ssid_length);
  config.password_length = random.size() * 2U;
  for (std::size_t i = 0; i < random.size(); ++i) {
    config.password[i * 2U] = hex[random[i] >> 4U];
    config.password[i * 2U + 1U] = hex[random[i] & 15U];
  }
  wipe(random.data(), random.size());
  return validLocalSetupAp(config);
}

bool RuntimeWifiStation::beginLocal(const RuntimeWifiConfig& setup_ap,
                                    const LocalWifiProfile& profile) noexcept {
  if (!validLocalSetupAp(setup_ap) || !validLocalWifiProfile(profile) || started_ ||
      (!initialized_ && !initialize(true)))
    return false;
  const auto mode = effectiveLocalWifiMode(profile, false);
  if (esp_wifi_set_mode(mode == LocalWifiMode::Ap ? WIFI_MODE_AP : WIFI_MODE_APSTA) != ESP_OK ||
      !configureAp(setup_ap) || (mode != LocalWifiMode::Ap && !configureStation(profile.station)) ||
      !startDriver())
    return false;
  // An immediate connection failure must leave the setup AP reachable.
  if (mode != LocalWifiMode::Ap)
    (void)esp_wifi_connect();
  return true;
}

bool RuntimeWifiStation::applyLocal(const LocalWifiProfile& profile) noexcept {
  if (!started_ || !ap_netif_ || !validLocalWifiProfile(profile))
    return false;
  // Stop the prior station, keep the setup AP and wait for its stop event.
  if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK)
    return false;
  for (unsigned attempt = 0; readiness().ready && attempt < 20U; ++attempt)
    vTaskDelay(pdMS_TO_TICKS(100U));
  if (readiness().ready)
    return false;
  if (profile.mode == LocalWifiMode::Ap)
    return true;
  if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK || !configureStation(profile.station))
    return false;
  return esp_wifi_connect() == ESP_OK;
}

bool RuntimeWifiStation::finishLocalSta() noexcept {
  return started_ && ap_netif_ && ready() && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK;
}

bool RuntimeWifiStation::retryLocalSta() noexcept {
  return started_ && ap_netif_ && esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK &&
         esp_wifi_connect() == ESP_OK;
}
bool RuntimeWifiStation::matchesLocalStation(const RuntimeWifiConfig& config) const noexcept {
  if (!ready() || !validRuntimeWifiConfig(config))
    return false;
  wifi_ap_record_t record{};
  if (esp_wifi_sta_get_ap_info(&record) != ESP_OK)
    return false;
  const auto length = strnlen(reinterpret_cast<const char*>(record.ssid), 32U);
  if (length != config.ssid_length || std::memcmp(record.ssid, config.ssid.data(), length) != 0)
    return false;
  auto* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_ip_info_t ip{};
  const auto observed = readiness();
  return netif && observed.ready && esp_netif_is_netif_up(netif) &&
         esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0U &&
         std::memcmp(&ip.ip.addr, observed.ipv4.data(), observed.ipv4.size()) == 0;
}

bool RuntimeWifiStation::scanLocal(LocalScanResult& result) noexcept {
  result = {};
  result.state = LocalScanState::Failed;
  if (!started_ || !apReadiness().ready)
    return false;
  wifi_mode_t original{};
  if (esp_wifi_get_mode(&original) != ESP_OK)
    return false;
  const bool temporary_sta = original == WIFI_MODE_AP;
  if (temporary_sta && esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK)
    return false;
  wifi_scan_config_t config{};
  config.show_hidden = false;
  config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  config.scan_time.active.min = 30U;
  config.scan_time.active.max = 100U;
  const auto scanned = esp_wifi_scan_start(&config, true);
  bool ok = scanned == ESP_OK;
  if (ok) {
    std::array<wifi_ap_record_t, 12U> records{};
    std::uint16_t count = records.size();
    ok = esp_wifi_scan_get_ap_records(&count, records.data()) == ESP_OK;
    if (ok) {
      for (std::size_t i = 0; i < count && i < records.size(); ++i) {
        const auto& record = records[i];
        const auto length = strnlen(reinterpret_cast<const char*>(record.ssid), 32U);
        if (!length)
          continue;
        auto& network = result.networks[result.count++];
        network.length = static_cast<std::uint8_t>(length);
        std::memcpy(network.ssid.data(), record.ssid, length);
        network.rssi = record.rssi;
        network.supported = record.authmode == WIFI_AUTH_WPA2_PSK ||
                            record.authmode == WIFI_AUTH_WPA_WPA2_PSK ||
                            record.authmode == WIFI_AUTH_WPA2_WPA3_PSK;
      }
    } else {
      (void)esp_wifi_clear_ap_list();
    }
  }
  if (temporary_sta && esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK)
    ok = false;
  result.state = ok ? LocalScanState::Ready : LocalScanState::Failed;
  if (!ok)
    result.count = 0U;
  return ok;
}

#endif

void RuntimeWifiStation::onEvent(void* context, esp_event_base_t base, std::int32_t id,
                                 void* event_data) noexcept {
  auto& self = *static_cast<RuntimeWifiStation*>(context);
#ifdef BLOOMML_LOCAL_HTTP
  if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START)
    self.observeAp(true);
  if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STOP)
    self.observeAp(false);
#endif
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
