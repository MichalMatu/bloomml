#pragma once

#include "climate/runtime/network/RuntimeWifiConfig.h"

#include <atomic>
#include <esp_event.h>

namespace growbox::app::climate_io::runtime {

// Sole station owner for a future explicitly enabled runtime composition.
// begin() is boot-time only, never on a climate tick. Firmware lifetime;
// no teardown/reinit, implicit reconnect, credential persistence or AP mode.
class RuntimeWifiStation final {
public:
  RuntimeWifiStation() = default;
  RuntimeWifiStation(const RuntimeWifiStation&) = delete;
  RuntimeWifiStation& operator=(const RuntimeWifiStation&) = delete;

  bool begin(const RuntimeWifiConfig& config) noexcept;
  bool ready() const noexcept {
    return ready_.load(std::memory_order_acquire);
  }
  bool started() const noexcept {
    return started_;
  }

private:
  static void onEvent(void* context, esp_event_base_t base, std::int32_t id,
                      void* event_data) noexcept;
  bool attempted_{};
  bool started_{};
  std::atomic<bool> ready_{false};
  esp_event_handler_instance_t wifi_handler_{};
  esp_event_handler_instance_t ip_handler_{};
};

} // namespace growbox::app::climate_io::runtime
