#include "climate/runtime/network/RuntimeWifiStation.h"

#include <cstring>
#include <esp_netif.h>
#include <esp_wifi.h>
#ifdef BLOOMML_LOCAL_HTTP
#include <cstdio>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_timer.h>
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
  // Preserve the effective SDK RX/TX defaults; no buffer-size override.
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
  ap.ap.authmode = config.password_length ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
  ap.ap.max_connection = 2U;
  ap.ap.beacon_interval = 100U;
  ap.ap.pmf_cfg.capable = config.password_length != 0U;
  ap.ap.pmf_cfg.required = false;
  if (config.password_length)
    ap.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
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
  // Obtain the same device identity without starting and stopping the RF
  // driver merely to generate an open AP SSID.
  std::array<std::uint8_t, 6U> mac{};
  if (esp_read_mac(mac.data(), ESP_MAC_WIFI_STA) != ESP_OK)
    return false;
  char ssid[24]{};
  const auto length =
      std::snprintf(ssid, sizeof(ssid), "BloomML-%02X%02X%02X", static_cast<unsigned>(mac[3]),
                    static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));
  if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(ssid))
    return false;
  config.ssid_length = static_cast<std::size_t>(length);
  std::memcpy(config.ssid.data(), ssid, config.ssid_length);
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
  // A continuously powered local panel favors predictable Wi-Fi latency.
  const auto ps_status = esp_wifi_set_ps(WIFI_PS_NONE);
  ESP_LOGI("LocalAp", "LOCAL_HTTP_WIFI_PS_NONE rc=%d", static_cast<int>(ps_status));
  // An immediate connection failure must leave the setup AP reachable.
  if (mode != LocalWifiMode::Ap) {
    const auto rc = esp_wifi_connect();
    ESP_LOGI("LocalWifi", "STA_CONNECT_START rc=%d", static_cast<int>(rc));
  }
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

bool RuntimeWifiStation::updateLocalAp(const RuntimeWifiConfig& config) noexcept {
  if (!started_ || !apReadiness().ready || !configureAp(config))
    return false;
  // Revoke existing associations so old open clients must authenticate again.
  return esp_wifi_deauth_sta(0U) == ESP_OK;
}

// Owner-only terminal fault path. SDK stop events invalidate readiness;
// do not manufacture a successful disconnect when the SDK rejects the stop.
bool RuntimeWifiStation::stopLocalForPersistenceFault() noexcept {
  if (!started_)
    return true;
  if (esp_wifi_stop() != ESP_OK)
    return false;
  started_ = false;
  return true;
}

void RuntimeWifiStation::reportLocalAp() noexcept {
  // Owner-task-only: the event callback updates counters; no expensive
  // driver/netif inspection or secret logging in the climate tick.
  if (!apReadiness().ready)
    return;
  wifi_config_t config{};
  const auto config_rc = esp_wifi_get_config(WIFI_IF_AP, &config);
  const int auth = config_rc == ESP_OK ? static_cast<int>(config.ap.authmode) : -1;
  const unsigned beacon = config_rc == ESP_OK ? config.ap.beacon_interval : 0U;
  const unsigned channel = config_rc == ESP_OK ? config.ap.channel : 0U;
  const int hidden = config_rc == ESP_OK ? config.ap.ssid_hidden : -1;
  const unsigned ssid_length = config_rc == ESP_OK ? config.ap.ssid_len : 0U;
  wipe(&config, sizeof(config));
  wifi_mode_t mode{};
  wifi_bandwidth_t bandwidth{};
  wifi_second_chan_t secondary{};
  std::uint8_t primary = 0U;
  std::uint8_t protocol = 0U;
  std::int8_t tx_power = 0;
  wifi_ps_type_t ps{};
  const auto mode_rc = esp_wifi_get_mode(&mode);
  const auto bw_rc = esp_wifi_get_bandwidth(WIFI_IF_AP, &bandwidth);
  const auto channel_rc = esp_wifi_get_channel(&primary, &secondary);
  const auto protocol_rc = esp_wifi_get_protocol(WIFI_IF_AP, &protocol);
  const auto power_rc = esp_wifi_get_max_tx_power(&tx_power);
  const auto ps_rc = esp_wifi_get_ps(&ps);
  ESP_LOGW("LocalAp",
           "AP_RADIO mode=%d bw=%d primary=%d secondary=%d protocol=%d "
           "tx_qdbm=%d ps=%d hidden=%d ssid_len=%u",
           mode_rc == ESP_OK ? static_cast<int>(mode) : -1,
           bw_rc == ESP_OK ? static_cast<int>(bandwidth) : -1,
           channel_rc == ESP_OK ? static_cast<int>(primary) : -1,
           channel_rc == ESP_OK ? static_cast<int>(secondary) : -1,
           protocol_rc == ESP_OK ? static_cast<int>(protocol) : -1,
           power_rc == ESP_OK ? static_cast<int>(tx_power) : -1,
           ps_rc == ESP_OK ? static_cast<int>(ps) : -1, hidden, ssid_length);
  wifi_sta_list_t clients{};
  const auto client_rc = esp_wifi_ap_get_sta_list(&clients);
  esp_netif_dhcp_status_t dhcp{};
  const auto dhcp_rc = esp_netif_dhcps_get_status(ap_netif_, &dhcp);
  ESP_LOGW("LocalAp",
           "AP_DIAG auth=%d ch=%u beacon=%u clients=%d dhcp=%d up=%d "
           "joins=%lu leaves=%lu assigned=%lu reason=%lu heap=%u largest=%u",
           auth, channel, beacon, client_rc == ESP_OK ? clients.num : -1,
           dhcp_rc == ESP_OK ? static_cast<int>(dhcp) : -1, esp_netif_is_netif_up(ap_netif_),
           static_cast<unsigned long>(ap_joins_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(ap_leaves_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(ap_ip_assignments_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(ap_last_leave_reason_.load(std::memory_order_relaxed)),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
           static_cast<unsigned>(
               heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
}

void RuntimeWifiStation::reportLocalStation() noexcept {
  // Owner task only. No SSID, MAC, credentials or raw configuration in logs.
  wifi_ap_record_t record{};
  const bool associated = esp_wifi_sta_get_ap_info(&record) == ESP_OK;
  const auto sta = readiness();
  ESP_LOGI("LocalWifi",
           "STA_DIAG associated=%d rssi_dbm=%d channel=%u ready=%d generation=%lu "
           "associations=%lu disconnects=%lu reason=%lu ip_assignments=%lu",
           associated, associated ? static_cast<int>(record.rssi) : 0,
           associated ? static_cast<unsigned>(record.primary) : 0U, sta.ready,
           static_cast<unsigned long>(sta.generation),
           static_cast<unsigned long>(sta_associations_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(sta_disconnects_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(sta_last_disconnect_reason_.load(std::memory_order_relaxed)),
           static_cast<unsigned long>(sta_ip_assignments_.load(std::memory_order_relaxed)));
}

bool RuntimeWifiStation::finishLocalSta() noexcept {
  return started_ && ap_netif_ && ready() && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK;
}

bool RuntimeWifiStation::retryLocalSta() noexcept {
  if (!started_ || !ap_netif_)
    return false;
  wifi_mode_t mode{};
  const auto mode_rc = esp_wifi_get_mode(&mode);
  if (mode_rc != ESP_OK) {
    ESP_LOGW("LocalWifi", "STA_RETRY_MODE_READ rc=%d", static_cast<int>(mode_rc));
    return false;
  }
  if (mode != WIFI_MODE_APSTA) {
    const auto rc = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (rc != ESP_OK) {
      ESP_LOGW("LocalWifi", "STA_RETRY_MODE_SET rc=%d", static_cast<int>(rc));
      return false;
    }
  }
  const auto rc = esp_wifi_connect();
  ESP_LOGI("LocalWifi", "STA_RETRY rc=%d", static_cast<int>(rc));
  return rc == ESP_OK;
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

bool RuntimeWifiStation::scanLocal(LocalScanResult& result, bool& mode_restore_failed) noexcept {
  mode_restore_failed = false;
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
  // Keep the shared AP/STA radio available to associated setup clients.
  // Per-request settings only; do not modify SDK connection-scan defaults.
  config.scan_time.active.min = 30U;
  config.scan_time.active.max = 60U;
  config.home_chan_dwell_time = 100U;
  config.coex_background_scan = true;
  const auto start_us = esp_timer_get_time();
  const auto leaves_before = ap_leaves_.load(std::memory_order_relaxed);
  const auto sta_before = readiness();
  const auto ap_before = apReadiness();
  ESP_LOGI("LocalAp",
           "LOCAL_SCAN_START mode=%d active_min_ms=%u active_max_ms=%u home_ms=%u coex=%d",
           static_cast<int>(original), static_cast<unsigned>(config.scan_time.active.min),
           static_cast<unsigned>(config.scan_time.active.max),
           static_cast<unsigned>(config.home_chan_dwell_time), config.coex_background_scan);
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
  if (temporary_sta && esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK) {
    mode_restore_failed = true;
    ok = false;
  }
  result.state = ok ? LocalScanState::Ready : LocalScanState::Failed;
  if (!ok)
    result.count = 0U;
  ESP_LOGI("LocalAp",
           "LOCAL_SCAN_END rc=%d ok=%d count=%u elapsed_ms=%lld leaves_delta=%lu "
           "ap_gen_before=%lu ap_gen_after=%lu sta_gen_before=%lu sta_gen_after=%lu",
           static_cast<int>(scanned), ok, static_cast<unsigned>(result.count),
           static_cast<long long>((esp_timer_get_time() - start_us) / 1000),
           static_cast<unsigned long>(ap_leaves_.load(std::memory_order_relaxed) - leaves_before),
           static_cast<unsigned long>(ap_before.generation),
           static_cast<unsigned long>(apReadiness().generation),
           static_cast<unsigned long>(sta_before.generation),
           static_cast<unsigned long>(readiness().generation));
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
  if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED)
    self.ap_joins_.fetch_add(1U, std::memory_order_relaxed);
  if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STADISCONNECTED) {
    self.ap_leaves_.fetch_add(1U, std::memory_order_relaxed);
    const auto* event = static_cast<const wifi_event_ap_stadisconnected_t*>(event_data);
    if (event)
      self.ap_last_leave_reason_.store(event->reason, std::memory_order_relaxed);
  }
  if (base == IP_EVENT && id == IP_EVENT_AP_STAIPASSIGNED)
    self.ap_ip_assignments_.fetch_add(1U, std::memory_order_relaxed);
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED)
    self.sta_associations_.fetch_add(1U, std::memory_order_relaxed);
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    const auto* event = static_cast<const wifi_event_sta_disconnected_t*>(event_data);
    if (event)
      self.sta_last_disconnect_reason_.store(event->reason, std::memory_order_relaxed);
    self.sta_disconnects_.fetch_add(1U, std::memory_order_relaxed);
  }
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
    self.sta_ip_assignments_.fetch_add(1U, std::memory_order_relaxed);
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
