#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/runtime/network/LocalWifiNvsStore.h"
#include <cstring>
#endif

namespace growbox::app::climate_io::runtime {

bool RuntimeWifiProvisioningTask::begin() noexcept {
  if (task_)
    return false;
  return xTaskCreate(entry, "wifi_provision", 8192U, this, tskIDLE_PRIORITY + 1U, &task_) == pdPASS;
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
  if (setup_ap_.ssid_length < ssid.size() && setup_ap_.password_length < password.size()) {
    std::memcpy(ssid.data(), setup_ap_.ssid.data(), setup_ap_.ssid_length);
    std::memcpy(password.data(), setup_ap_.password.data(), setup_ap_.password_length);
  }
  portEXIT_CRITICAL(&lock_);
}

void RuntimeWifiProvisioningTask::runLocal() noexcept {
  portENTER_CRITICAL(&lock_);
  state_ = State::Running;
  portEXIT_CRITICAL(&lock_);
  LocalWifiNvsStore store;
  RuntimeWifiConfig setup{};
  LocalWifiProfile profile{};
  const auto setup_status = store.loadSetupAp(setup);
  const bool existing = setup_status == LocalWifiStoreResult::Ok && setup.ssid_length < 28U &&
                        setup.password_length == 24U;
  const bool created = !existing && setup_status != LocalWifiStoreResult::Unavailable &&
                       station_.generateLocalSetupAp(setup) &&
                       store.saveSetupAp(setup) == LocalWifiStoreResult::Ok;
  // Missing/corrupt station profile means protected AP recovery, not erase.
  (void)store.loadProfile(profile);
  const bool ok = (existing || created) && station_.beginLocal(setup, profile);
  portENTER_CRITICAL(&lock_);
  if (ok) {
    setup_ap_ = setup;
    configured_mode_ = profile.mode;
  }
  state_ = ok ? State::Started : State::Failed;
  portEXIT_CRITICAL(&lock_);
  clearRuntimeWifiConfig(setup);
  if (!ok) {
    clearRuntimeWifiConfig(profile.station);
    return;
  }

  unsigned retry_ticks = 0U;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000U));
    LocalWifiProfile candidate{};
    portENTER_CRITICAL(&lock_);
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
    if (scan) {
      LocalScanResult result{};
      (void)station_.scanLocal(result);
      portENTER_CRITICAL(&lock_);
      scan_result_ = result;
      local_busy_ = false;
      portEXIT_CRITICAL(&lock_);
      continue;
    }
    if (queued) {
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
      const bool saved = confirmed && store.saveProfile(candidate) == LocalWifiStoreResult::Ok;
      if (saved) {
        clearRuntimeWifiConfig(profile.station);
        profile = candidate;
      } else {
        // A failed association must leave the known-good profile and setup AP.
        (void)station_.applyLocal(profile);
      }
      clearRuntimeWifiConfig(candidate.station);
      portENTER_CRITICAL(&lock_);
      configured_mode_ = profile.mode;
      local_busy_ = false;
      local_result_ = saved ? LocalResult::Saved : LocalResult::Failed;
      portEXIT_CRITICAL(&lock_);
      retry_ticks = 0U;
      // Preserve a short result-readback window on the AP before STA-only.
      vTaskDelay(pdMS_TO_TICKS(10000U));
      continue;
    }
    if (profile.mode == LocalWifiMode::Ap)
      continue;
    if (station_.matchesLocalStation(profile.station)) {
      retry_ticks = 0U;
      if (profile.mode == LocalWifiMode::Sta && apReadiness().ready)
        (void)station_.finishLocalSta();
    } else if (!apReadiness().ready || ++retry_ticks >= 10U) {
      retry_ticks = 0U;
      (void)station_.retryLocalSta();
    }
  }
}
#endif

} // namespace growbox::app::climate_io::runtime
