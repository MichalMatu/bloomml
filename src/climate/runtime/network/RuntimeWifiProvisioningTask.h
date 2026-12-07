#pragma once

#include "climate/runtime/network/RuntimeWifiProvisioning.h"
#include "climate/runtime/network/RuntimeWifiStation.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace growbox::app::climate_io::runtime {

// Firmware-lifetime one-shot task. Wi-Fi initialization never runs in the
// service console or climate tick. No retry or persistent credentials.
class RuntimeWifiProvisioningTask final {
public:
  RuntimeWifiProvisioningTask() = default;
  RuntimeWifiProvisioningTask(const RuntimeWifiProvisioningTask&) = delete;
  RuntimeWifiProvisioningTask& operator=(const RuntimeWifiProvisioningTask&) = delete;
  static constexpr std::uint32_t taskStackBytes() noexcept {
    return 8192U;
  }
  bool begin() noexcept;
  bool submit(const RuntimeWifiConfig& config) noexcept;
  bool ready() const noexcept {
    return station_.ready();
  }
  WifiReadiness readiness() const noexcept {
    return station_.readiness();
  }
  const char* status() const noexcept;
#ifdef BLOOMML_LOCAL_HTTP
  WifiReadiness apReadiness() const noexcept {
    return station_.apReadiness();
  }
  WifiReadiness listenerReadiness() const noexcept;
  LocalWifiMode configuredMode() const noexcept;
  bool submitLocal(const LocalWifiProfile& profile) noexcept;
  bool submitLocalApPassword(const RuntimeWifiConfig& password) noexcept;
  bool apProtected() const noexcept;
  bool localBusy() const noexcept;
  bool requestLocalScan() noexcept;
  LocalScanResult localScan() const noexcept;
  const char* localResult() const noexcept;
  bool internetTimeEnabled() const noexcept;
  bool submitInternetTime(bool enabled) noexcept;
  void completeNetworkClock() noexcept;
  bool takeNetworkClock(std::uint64_t now_ms, std::uint64_t& utc_s) noexcept;
  // Physical display receives SSID and password state, never the secret.
  void readSetupDisplay(std::array<char, 28U>& ssid,
                        std::array<char, 28U>& password) const noexcept;
#endif

private:
  enum class State { Idle, Queued, Running, Started, Failed };
  static void entry(void* context) noexcept;
  RuntimeWifiStation station_;
  RuntimeWifiConfig pending_{};
#ifdef BLOOMML_LOCAL_HTTP
  RuntimeWifiConfig setup_ap_{};
  RuntimeWifiConfig ap_pending_{};
  bool ap_queued_{};
  LocalWifiMode configured_mode_{LocalWifiMode::Ap};
  LocalWifiProfile local_pending_{};
  bool local_queued_{};
  bool local_busy_{};
  bool local_restore_pending_{};   // shared clock admission, guarded by lock_
  bool local_persistence_fault_{}; // terminal uncertainty, guarded by lock_
  bool scan_queued_{};
  LocalScanResult scan_result_{};
  enum class LocalResult { Idle, Pending, Saved, Failed };
  LocalResult local_result_{LocalResult::Idle};
  void runLocal() noexcept;
  void holdLocalPersistence() noexcept;
  void observeNetworkClock(const WifiReadiness& sta) noexcept;
  void stopNetworkClock() noexcept;
  bool internet_time_enabled_{};
  bool internet_time_queued_{};
  bool internet_time_pending_{};
  bool network_clock_inflight_{};
  bool network_clock_started_{};
  std::uint32_t network_clock_started_generation_{};
  std::uint64_t network_clock_retry_ms_{};
#endif
  mutable portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  State state_{State::Idle};
  TaskHandle_t task_{};
};

} // namespace growbox::app::climate_io::runtime
