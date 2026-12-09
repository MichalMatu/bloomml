#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/input/rtc/NetworkClockSample.h"
#include "climate/runtime/network/LocalWifiNvsStore.h"
#include "climate/runtime/network/LocalWifiPersistenceDecision.h"
#include "climate/runtime/network/LocalWifiRestore.h"
#include "climate/runtime/network/LocalWifiRetry.h"
#include <cstring>
#include <esp_log.h>
#include <esp_netif_sntp.h>
#include <esp_timer.h>
#endif

namespace growbox::app::climate_io::runtime {

bool RuntimeWifiProvisioningTask::begin() noexcept {
  if (task_)
    return false;
  return xTaskCreate(entry, "wifi_provision", taskStackBytes(), this, tskIDLE_PRIORITY + 1U,
                     &task_) == pdPASS;
}

bool RuntimeWifiProvisioningTask::submit(const RuntimeWifiConfig& config) noexcept {
#ifdef BLOOMML_LOCAL_HTTP
  // Automatic local setup owns the station. Historical USB provisioning
  // cannot replace its mode or credentials.
  (void)config;
  return false;
#else
  if (!task_ || !validRuntimeWifiConfig(config))
    return false;
  portENTER_CRITICAL(&lock_);
  const bool accepted = state_ == State::Idle;
  if (accepted) {
    pending_ = config;
    state_ = State::Queued;
  }
  portEXIT_CRITICAL(&lock_);
  if (accepted)
    xTaskNotifyGive(task_);
  return accepted;
#endif
}

const char* RuntimeWifiProvisioningTask::status() const noexcept {
  portENTER_CRITICAL(&lock_);
  const auto state = state_;
  portEXIT_CRITICAL(&lock_);
  switch (state) {
  case State::Idle:
    return "idle";
  case State::Queued:
    return "queued";
  case State::Running:
    return "initializing";
  case State::Started:
    return "started";
  case State::Failed:
    return "failed";
  }
  return "unknown";
}

void RuntimeWifiProvisioningTask::entry(void* context) noexcept {
  auto& self = *static_cast<RuntimeWifiProvisioningTask*>(context);
#ifdef BLOOMML_LOCAL_HTTP
  self.runLocal();
#else
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
  RuntimeWifiConfig config{};
  portENTER_CRITICAL(&self.lock_);
  config = self.pending_;
  clearRuntimeWifiConfig(self.pending_);
  self.state_ = State::Running;
  portEXIT_CRITICAL(&self.lock_);
  const bool ok = self.station_.begin(config);
  clearRuntimeWifiConfig(config);
  portENTER_CRITICAL(&self.lock_);
  self.state_ = ok ? State::Started : State::Failed;
  portEXIT_CRITICAL(&self.lock_);
  // Task handle is never reused; state prevents any later submission.
#endif
  vTaskDelete(nullptr);
}

#ifdef BLOOMML_LOCAL_HTTP
WifiReadiness RuntimeWifiProvisioningTask::listenerReadiness() const noexcept {
  portENTER_CRITICAL(&lock_);
  const bool fault = local_persistence_fault_;
  portEXIT_CRITICAL(&lock_);
  if (fault)
    return {};
  const auto ap = apReadiness();
  const auto sta = readiness();
  // Both independent event counters are monotonic and individually bounded
  // by 0x7fffffff. Any interface/address change invalidates old admissions.
  return {ap.ready || sta.ready, ap.generation + sta.generation, ap.ready ? ap.ipv4 : sta.ipv4};
}

LocalWifiMode RuntimeWifiProvisioningTask::configuredMode() const noexcept {
  portENTER_CRITICAL(&lock_);
  const auto mode = configured_mode_;
  portEXIT_CRITICAL(&lock_);
  return mode;
}

bool RuntimeWifiProvisioningTask::submitLocal(const LocalWifiProfile& profile) noexcept {
  if (!validLocalWifiProfile(profile) || !apReadiness().ready)
    return false;
  portENTER_CRITICAL(&lock_);
  const bool accepted = state_ == State::Started && !local_busy_;
  if (accepted) {
    local_pending_ = profile;
    local_queued_ = true;
    local_busy_ = true;
    local_result_ = LocalResult::Pending;
  }
  portEXIT_CRITICAL(&lock_);
  return accepted;
}

bool RuntimeWifiProvisioningTask::internetTimeEnabled() const noexcept {
  portENTER_CRITICAL(&lock_);
  const bool enabled = internet_time_enabled_;
  portEXIT_CRITICAL(&lock_);
  return enabled;
}

bool RuntimeWifiProvisioningTask::submitInternetTime(bool enabled) noexcept {
  if (!apReadiness().ready)
    return false;
  portENTER_CRITICAL(&lock_);
  const bool accepted = state_ == State::Started && !local_busy_;
  if (accepted) {
    internet_time_pending_ = enabled;
    internet_time_queued_ = true;
    local_busy_ = true;
    local_result_ = LocalResult::Pending;
  }
  portEXIT_CRITICAL(&lock_);
  return accepted;
}

bool RuntimeWifiProvisioningTask::apProtected() const noexcept {
  portENTER_CRITICAL(&lock_);
  const bool protected_ap = setup_ap_.password_length != 0U;
  portEXIT_CRITICAL(&lock_);
  return protected_ap;
}

bool RuntimeWifiProvisioningTask::submitLocalApPassword(
    const RuntimeWifiConfig& password) noexcept {
  if (!apReadiness().ready)
    return false;
  portENTER_CRITICAL(&lock_);
  RuntimeWifiConfig candidate = setup_ap_;
  candidate.password = password.password;
  candidate.password_length = password.password_length;
  const bool accepted = state_ == State::Started && !local_busy_ && validLocalSetupAp(candidate);
  if (accepted) {
    ap_pending_ = candidate;
    ap_queued_ = true;
    local_busy_ = true;
    local_result_ = LocalResult::Pending;
  }
  clearRuntimeWifiConfig(candidate);
  portEXIT_CRITICAL(&lock_);
  return accepted;
}

bool RuntimeWifiProvisioningTask::requestLocalScan() noexcept {
  if (!apReadiness().ready)
    return false;
  portENTER_CRITICAL(&lock_);
  const bool accepted = state_ == State::Started && !local_busy_;
  if (accepted) {
    local_busy_ = true;
    scan_queued_ = true;
    scan_result_ = {};
    scan_result_.state = LocalScanState::Pending;
  }
  portEXIT_CRITICAL(&lock_);
  return accepted;
}

LocalScanResult RuntimeWifiProvisioningTask::localScan() const noexcept {
  portENTER_CRITICAL(&lock_);
  const auto result = scan_result_;
  portEXIT_CRITICAL(&lock_);
  return result;
}

bool RuntimeWifiProvisioningTask::localBusy() const noexcept {
  portENTER_CRITICAL(&lock_);
  const bool busy = local_busy_;
  portEXIT_CRITICAL(&lock_);
  return busy;
}

const char* RuntimeWifiProvisioningTask::localResult() const noexcept {
  portENTER_CRITICAL(&lock_);
  const auto result = local_result_;
  portEXIT_CRITICAL(&lock_);
  switch (result) {
  case LocalResult::Idle:
    return "idle";
  case LocalResult::Pending:
    return "pending";
  case LocalResult::Saved:
    return "saved";
  case LocalResult::Failed:
    return "failed";
  }
  return "failed";
}

void RuntimeWifiProvisioningTask::readSetupDisplay(std::array<char, 28U>& ssid,
                                                   std::array<char, 28U>& password) const noexcept {
  ssid.fill(0);
  password.fill(0);
  if (!apReadiness().ready)
    return;
  portENTER_CRITICAL(&lock_);
  if (!local_persistence_fault_ && setup_ap_.ssid_length < ssid.size()) {
    std::memcpy(ssid.data(), setup_ap_.ssid.data(), setup_ap_.ssid_length);
    const char* state = setup_ap_.password_length ? "Set" : "None";
    std::memcpy(password.data(), state, std::strlen(state));
  }
  portEXIT_CRITICAL(&lock_);
}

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

// A persistent verification failure is terminal for this Wi-Fi owner.
// Do not guess which configuration survived, rewrite NVS, or leave a
// possibly downgraded setup AP serving the panel. USB diagnostics remain.
void RuntimeWifiProvisioningTask::holdLocalPersistence() noexcept {
  portENTER_CRITICAL(&lock_);
  local_persistence_fault_ = true;
  internet_time_enabled_ = false;
  local_result_ = LocalResult::Failed;
  local_busy_ = false;
  state_ = State::Failed;
  portEXIT_CRITICAL(&lock_);
  stopNetworkClock();
  const bool stopped = station_.stopLocalForPersistenceFault();
  ESP_LOGE("LocalWifi", "Durable Wi-Fi setting indeterminate; service held, radio_stop=%d",
           stopped);
}

void RuntimeWifiProvisioningTask::runLocal() noexcept {
  portENTER_CRITICAL(&lock_);
  state_ = State::Running;
  portEXIT_CRITICAL(&lock_);
  LocalWifiNvsStore store;
  RuntimeWifiConfig setup{};
  LocalWifiProfile profile{};
  const auto setup_status = store.loadSetupAp(setup);
  const bool existing = setup_status == LocalWifiStoreResult::Ok && setup.ssid_length < 28U;
  // Missing v2 record means fresh open AP, including the deliberate v1 migration.
  // Never downgrade an unreadable or corrupt v2 protected record to open.
  const bool created = setup_status == LocalWifiStoreResult::Missing &&
                       station_.generateLocalSetupAp(setup) &&
                       store.saveSetupAp(setup) == LocalWifiStoreResult::Ok;
  // Missing/corrupt station profile means AP recovery, not erase.
  (void)store.loadProfile(profile);
  bool internet_time = false;
  (void)store.loadInternetTime(internet_time);
  const bool ok = (existing || created) && station_.beginLocal(setup, profile);
  portENTER_CRITICAL(&lock_);
  if (ok) {
    setup_ap_ = setup;
    configured_mode_ = profile.mode;
    internet_time_enabled_ = internet_time;
  }
  state_ = ok ? State::Started : State::Failed;
  portEXIT_CRITICAL(&lock_);
  clearRuntimeWifiConfig(setup);
  if (!ok) {
    clearRuntimeWifiConfig(profile.station);
    return;
  }

  LocalWifiRestore restore;
  LocalWifiRetry retry;
  const auto now_ms = [] { return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U; };
  // beginLocal already requested the first association when STA is enabled.
  retry.attempted(now_ms(), true);
  unsigned diagnostic_ticks = 14U;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000U));
    if (++diagnostic_ticks >= 15U) {
      diagnostic_ticks = 0U;
      station_.reportLocalAp();
      station_.reportLocalStation();
    }
    LocalWifiProfile candidate{};
    RuntimeWifiConfig ap_candidate{};
    portENTER_CRITICAL(&lock_);
    // Only the owner applies and persists settings. A previously admitted
    // RTC correction must finish before the new setting can be acknowledged.
    const bool time_change = internet_time_queued_ && !network_clock_inflight_;
    const bool requested_time = internet_time_pending_;
    if (time_change)
      internet_time_queued_ = false;
    const bool waiting_time = internet_time_queued_;
    const bool ap_change = ap_queued_;
    if (ap_change) {
      ap_candidate = ap_pending_;
      clearRuntimeWifiConfig(ap_pending_);
      ap_queued_ = false;
    }
    const bool queued = local_queued_;
    const bool scan = scan_queued_;
    scan_queued_ = false;
    if (queued) {
      candidate = local_pending_;
      clearRuntimeWifiConfig(local_pending_.station);
      local_pending_.mode = LocalWifiMode::Ap;
      local_queued_ = false;
    }
    portEXIT_CRITICAL(&lock_);
    if (waiting_time)
      continue;
    if (time_change) {
      stopNetworkClock();
      const auto decision = localWifiPersistenceDecision(store.saveInternetTime(requested_time));
      if (decision == LocalWifiPersistenceDecision::Hold) {
        clearRuntimeWifiConfig(profile.station);
        holdLocalPersistence();
        return;
      }
      const bool saved = decision == LocalWifiPersistenceDecision::Saved;
      portENTER_CRITICAL(&lock_);
      if (saved)
        internet_time_enabled_ = requested_time;
      local_result_ = saved ? LocalResult::Saved : LocalResult::Failed;
      local_busy_ = false;
      portEXIT_CRITICAL(&lock_);
      network_clock_retry_ms_ = 0U;
      ESP_LOGI("LocalNtp", "Internet time setting saved=%d enabled=%d", saved,
               internetTimeEnabled());
      continue;
    }
    if (ap_change) {
      stopNetworkClock();
      // Let the accepted HTTP response leave before changing AP association.
      vTaskDelay(pdMS_TO_TICKS(1500U));
      const bool applied = station_.updateLocalAp(ap_candidate);
      const auto decision = localWifiPersistenceDecision(
          applied ? store.saveSetupAp(ap_candidate) : LocalWifiStoreResult::Unavailable);
      if (decision == LocalWifiPersistenceDecision::Hold) {
        clearRuntimeWifiConfig(ap_candidate);
        clearRuntimeWifiConfig(profile.station);
        holdLocalPersistence();
        return;
      }
      const bool saved = decision == LocalWifiPersistenceDecision::Saved;
      if (!saved) {
        // No persistence mutation attempted, or previous record verified.
        RuntimeWifiConfig previous{};
        portENTER_CRITICAL(&lock_);
        previous = setup_ap_;
        portEXIT_CRITICAL(&lock_);
        const bool restored = station_.updateLocalAp(previous);
        clearRuntimeWifiConfig(previous);
        if (!restored) {
          // A failed rollback is not an admitted configuration.
          portENTER_CRITICAL(&lock_);
          state_ = State::Failed;
          portEXIT_CRITICAL(&lock_);
        }
      }
      portENTER_CRITICAL(&lock_);
      if (saved) {
        clearRuntimeWifiConfig(setup_ap_);
        setup_ap_ = ap_candidate;
      }
      clearRuntimeWifiConfig(ap_candidate);
      local_result_ = saved ? LocalResult::Saved : LocalResult::Failed;
      local_busy_ = false;
      const bool failed = state_ == State::Failed;
      portEXIT_CRITICAL(&lock_);
      if (failed)
        return;
      continue;
    }
    if (scan) {
      LocalScanResult result{};
      bool mode_restore_failed = false;
      (void)station_.scanLocal(result, mode_restore_failed);
      if (mode_restore_failed) {
        stopNetworkClock();
        restore.begin();
      }
      portENTER_CRITICAL(&lock_);
      local_restore_pending_ = restore.pending();
      scan_result_ = result;
      local_busy_ = false;
      portEXIT_CRITICAL(&lock_);
      continue;
    }
    if (queued) {
      stopNetworkClock();
      // Keep AP reachable during trial, commit only after new readiness.
      // No flash write or Wi-Fi operation happens in the request handler.
      const auto baseline = readiness().generation;
      const bool applied = station_.applyLocal(candidate);
      bool confirmed = false;
      if (applied) {
        for (unsigned tick = 0; tick < 30U; ++tick) {
          const auto sta = readiness();
          if (candidate.mode == LocalWifiMode::Ap
                  ? apReadiness().ready && !sta.ready
                  : sta.ready && sta.generation > baseline &&
                        station_.matchesLocalStation(candidate.station)) {
            confirmed = true;
            break;
          }
          vTaskDelay(pdMS_TO_TICKS(1000U));
        }
      }
      const auto decision = localWifiPersistenceDecision(
          confirmed ? store.saveProfile(candidate) : LocalWifiStoreResult::Unavailable);
      if (decision == LocalWifiPersistenceDecision::Hold) {
        clearRuntimeWifiConfig(candidate.station);
        clearRuntimeWifiConfig(profile.station);
        holdLocalPersistence();
        return;
      }
      const bool saved = decision == LocalWifiPersistenceDecision::Saved;
      if (saved) {
        clearRuntimeWifiConfig(profile.station);
        profile = candidate;
        restore.clear();
      } else {
        // Reinstall the known-good credentials/mode; an SDK connect request
        // alone is not recovery. Keep AP configuration admission available.
        restore.begin();
        restore.step(station_, profile);
      }
      clearRuntimeWifiConfig(candidate.station);
      portENTER_CRITICAL(&lock_);
      configured_mode_ = profile.mode;
      local_restore_pending_ = restore.pending();
      local_busy_ = false;
      local_result_ = saved ? LocalResult::Saved : LocalResult::Failed;
      portEXIT_CRITICAL(&lock_);
      retry.attempted(now_ms(), true);
      // Preserve a short result-readback window on the AP before STA-only.
      vTaskDelay(pdMS_TO_TICKS(10000U));
      continue;
    }
    if (restore.pending()) {
      stopNetworkClock();
      restore.step(station_, profile);
      portENTER_CRITICAL(&lock_);
      local_restore_pending_ = restore.pending();
      portEXIT_CRITICAL(&lock_);
      // Skip regular retry/STA-only teardown until restoration is confirmed.
      continue;
    }
    if (profile.mode == LocalWifiMode::Ap) {
      stopNetworkClock();
      continue;
    }
    if (station_.matchesLocalStation(profile.station)) {
      observeNetworkClock(readiness());
      retry.matched();
      if (profile.mode == LocalWifiMode::Sta && apReadiness().ready)
        (void)station_.finishLocalSta();
    } else {
      stopNetworkClock();
      if (retry.due(now_ms())) {
        const bool accepted = station_.retryLocalSta();
        retry.attempted(now_ms(), accepted);
      }
    }
  }
}
#endif

} // namespace growbox::app::climate_io::runtime
