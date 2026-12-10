#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"

#ifdef BLOOMML_LOCAL_HTTP
#include "climate/input/rtc/NetworkClockSample.h"
#include <esp_log.h>
#include <esp_netif_sntp.h>
#include <esp_timer.h>

namespace growbox::app::climate_io::runtime {
namespace {
// SDK callbacks run on the TCP/IP context. Exchange only fixed-size evidence;
// never access the RTC, schedule, outputs, or network owner from the callback.
portMUX_TYPE network_clock_lock = portMUX_INITIALIZER_UNLOCKED;
NetworkClockSample network_clock_sample{};
NetworkClockSample network_clock_candidate{};
std::uint32_t network_clock_generation{};
bool network_clock_pending{};

void onNetworkClock(struct timeval* value) {
  if (value == nullptr || value->tv_sec < 0 || value->tv_usec < 0 || value->tv_usec >= 1000000)
    return;
  const auto utc = static_cast<std::uint64_t>(value->tv_sec);
  const auto now_ms = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
  portENTER_CRITICAL(&network_clock_lock);
  if (network_clock_generation != 0U) {
    network_clock_sample = {utc, now_ms, network_clock_generation};
    network_clock_pending = true;
  }
  portEXIT_CRITICAL(&network_clock_lock);
}
} // namespace

// Called only by the existing provisioning owner task. The SDK's default
// SNTP implementation updates its own system clock; that is NOT RTC authority.
void RuntimeWifiProvisioningTask::stopNetworkClock() noexcept {
  portENTER_CRITICAL(&network_clock_lock);
  network_clock_generation = 0U;
  network_clock_sample = {};
  network_clock_candidate = {};
  network_clock_pending = false;
  portEXIT_CRITICAL(&network_clock_lock);
  if (network_clock_started_) {
    esp_netif_sntp_deinit();
    network_clock_started_ = false;
  }
  network_clock_started_generation_ = 0U;
}

void RuntimeWifiProvisioningTask::observeNetworkClock(const WifiReadiness& sta) noexcept {
  if (!internetTimeEnabled()) {
    stopNetworkClock();
    return;
  }
  if (!sta.ready || sta.generation == 0U ||
      (network_clock_started_ && network_clock_started_generation_ != sta.generation))
    stopNetworkClock();
  if (!sta.ready || sta.generation == 0U)
    return;

  if (!network_clock_started_) {
    const auto now_ms = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
    if (now_ms < network_clock_retry_ms_)
      return;
    // Configure only the locally approved HTTP profile, and start only on STA.
    // No sync wait: SDK transport operates asynchronously.
    esp_sntp_config_t config{};
    config.start = true;
    config.sync_cb = onNetworkClock;
    config.num_of_servers = 1U;
    config.servers[0] = "pool.ntp.org";
    portENTER_CRITICAL(&network_clock_lock);
    network_clock_generation = sta.generation;
    network_clock_pending = false;
    portEXIT_CRITICAL(&network_clock_lock);
    const auto rc = esp_netif_sntp_init(&config);
    if (rc != ESP_OK) {
      stopNetworkClock();
      network_clock_retry_ms_ = now_ms + 60000U;
      ESP_LOGW("LocalNtp", "SNTP init failed rc=%d", static_cast<int>(rc));
      return;
    }
    network_clock_started_ = true;
    network_clock_started_generation_ = sta.generation;
    ESP_LOGI("LocalNtp", "SNTP observation started generation=%lu",
             static_cast<unsigned long>(sta.generation));
  }

  NetworkClockSample sample{};
  bool pending = false;
  portENTER_CRITICAL(&network_clock_lock);
  pending = network_clock_pending;
  sample = network_clock_sample;
  network_clock_pending = false;
  portEXIT_CRITICAL(&network_clock_lock);
  if (pending) {
    const auto current = readiness();
    const auto now_ms = static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
    std::uint64_t utc_s{};
    if (networkClockAtCapture(sample, current.ready, current.generation, now_ms, utc_s)) {
      portENTER_CRITICAL(&network_clock_lock);
      if (network_clock_generation == sample.station_generation)
        network_clock_candidate = sample;
      portEXIT_CRITICAL(&network_clock_lock);
      ESP_LOGI("LocalNtp", "SNTP observation valid generation=%lu utc_s=%llu rtc_write=0",
               static_cast<unsigned long>(current.generation),
               static_cast<unsigned long long>(utc_s));
    } else
      ESP_LOGW("LocalNtp", "SNTP observation discarded rtc_write=0");
  }
}

bool RuntimeWifiProvisioningTask::takeNetworkClock(std::uint64_t now_ms,
                                                   std::uint64_t& utc_s) noexcept {
  NetworkClockSample sample{};
  portENTER_CRITICAL(&network_clock_lock);
  sample = network_clock_candidate;
  network_clock_candidate = {};
  portEXIT_CRITICAL(&network_clock_lock);
  const auto sta = readiness();
  portENTER_CRITICAL(&lock_);
  const bool accepted = internet_time_enabled_ && !local_busy_ && !local_restore_pending_ &&
                        !network_clock_inflight_ && configured_mode_ != LocalWifiMode::Ap &&
                        networkClockAtCapture(sample, sta.ready, sta.generation, now_ms, utc_s);
  if (accepted)
    network_clock_inflight_ = true;
  else
    utc_s = 0U;
  portEXIT_CRITICAL(&lock_);
  return accepted;
}

void RuntimeWifiProvisioningTask::completeNetworkClock() noexcept {
  portENTER_CRITICAL(&lock_);
  network_clock_inflight_ = false;
  portEXIT_CRITICAL(&lock_);
}

} // namespace growbox::app::climate_io::runtime
#endif
