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
  bool begin() noexcept;
  bool submit(const RuntimeWifiConfig& config) noexcept;
  bool ready() const noexcept {
    return station_.ready();
  }
  WifiReadiness readiness() const noexcept {
    return station_.readiness();
  }
  const char* status() const noexcept;

private:
  enum class State { Idle, Queued, Running, Started, Failed };
  static void entry(void* context) noexcept;
  RuntimeWifiStation station_;
  RuntimeWifiConfig pending_{};
  mutable portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  State state_{State::Idle};
  TaskHandle_t task_{};
};

} // namespace growbox::app::climate_io::runtime
