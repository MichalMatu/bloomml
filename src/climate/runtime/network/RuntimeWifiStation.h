#pragma once

#include "climate/runtime/network/RuntimeWifiConfig.h"

#include "climate/runtime/network/WifiReadinessState.h"
#include <esp_event.h>
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/runtime/network/LocalWifiProfile.h"
#include "climate/runtime/network/LocalWifiScan.h"
#include <atomic>
#include <esp_netif.h>
#endif

namespace growbox::app::climate_io::runtime {

// Sole station owner for a future explicitly enabled runtime composition.
// begin() is boot-time only, never on a climate tick. Firmware lifetime;
// legacy station begin remains one-shot. The local HTTP profile additionally
// exposes owner-task-only mode operations; no second driver/event loop.
class RuntimeWifiStation final {
public:
  RuntimeWifiStation() = default;
  RuntimeWifiStation(const RuntimeWifiStation&) = delete;
  RuntimeWifiStation& operator=(const RuntimeWifiStation&) = delete;

  bool begin(const RuntimeWifiConfig& config) noexcept;
#ifdef BLOOMML_LOCAL_HTTP
  // Only the provisioning owner task may call these, never an HTTP handler.
  // Local startup retains a setup AP until STA is proven ready.
  bool generateLocalSetupAp(RuntimeWifiConfig& config) noexcept;
  bool beginLocal(const RuntimeWifiConfig& setup_ap, const LocalWifiProfile& profile) noexcept;
  bool applyLocal(const LocalWifiProfile& profile) noexcept;
  bool updateLocalAp(const RuntimeWifiConfig& config) noexcept;
  bool stopLocalForPersistenceFault() noexcept;
  void reportLocalAp() noexcept;
  void reportLocalStation() noexcept;
  bool finishLocalSta() noexcept;
  bool retryLocalSta() noexcept;
  // Distinguish ordinary scan failure from failure to restore AP-only mode.
  bool scanLocal(LocalScanResult& result, bool& mode_restore_failed) noexcept;
  bool matchesLocalStation(const RuntimeWifiConfig& config) const noexcept;
  WifiReadiness apReadiness() const noexcept {
    return ap_readiness_.read();
  }
#endif
  bool ready() const noexcept {
    return readiness().ready;
  }
  WifiReadiness readiness() const noexcept {
    return readiness_.read();
  }
  bool started() const noexcept {
    return started_;
  }

private:
  bool initialize(bool with_ap) noexcept;
  bool configureStation(const RuntimeWifiConfig& config) noexcept;
  bool startDriver() noexcept;
#ifdef BLOOMML_LOCAL_HTTP
  bool configureAp(const RuntimeWifiConfig& config) noexcept;
  void observeAp(bool active) noexcept;
  esp_netif_t* ap_netif_{};
  WifiReadinessState ap_readiness_{};
  std::atomic<std::uint32_t> ap_joins_{0U};
  std::atomic<std::uint32_t> ap_leaves_{0U};
  std::atomic<std::uint32_t> ap_ip_assignments_{0U};
  std::atomic<std::uint32_t> ap_last_leave_reason_{0U};
  std::atomic<std::uint32_t> sta_associations_{0U};
  std::atomic<std::uint32_t> sta_disconnects_{0U};
  std::atomic<std::uint32_t> sta_last_disconnect_reason_{0U};
  std::atomic<std::uint32_t> sta_ip_assignments_{0U};
#endif
  static void onEvent(void* context, esp_event_base_t base, std::int32_t id,
                      void* event_data) noexcept;
  bool attempted_{};
  bool initialized_{};
  bool started_{};
  WifiReadinessState readiness_{};
  esp_event_handler_instance_t wifi_handler_{};
  esp_event_handler_instance_t ip_handler_{};
};

} // namespace growbox::app::climate_io::runtime
