#pragma once

#include "climate/runtime/network/ShellyReadOnlyMailbox.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace growbox::app::climate_io::runtime {

// Explicitly started, firmware-lifetime owner. The first integration must
// allocate it in static storage; there is no stop/restart or destructor
// protocol yet. This class is not instantiated by current firmware.
class ShellyReadOnlyWorker final {
public:
  explicit ShellyReadOnlyWorker(ShellyReadOnlyLocation location) noexcept
      : ShellyReadOnlyWorker(ShellyReadOnlyTargets::single(location)) {}
  explicit ShellyReadOnlyWorker(ShellyReadOnlyTargets targets) noexcept
      : mailbox_(targets), http_(targets), valid_(targets.valid()) {}
  ShellyReadOnlyWorker(const ShellyReadOnlyWorker&) = delete;
  ShellyReadOnlyWorker& operator=(const ShellyReadOnlyWorker&) = delete;

  bool begin() noexcept;
  bool submit(const output::ShellyRpcRequest& request, std::uint64_t deadline_ms) noexcept;
  bool poll(output::ShellyRpcResponse& response,
            ShellyReadOnlyDiagnostic* diagnostic = nullptr) noexcept;
  void cancel() noexcept {
    mailbox_.cancel();
  }
  bool idle() const noexcept {
    return mailbox_.idle();
  }

private:
  static void entry(void* context) noexcept;
  static std::uint64_t nowMs() noexcept;
  ShellyReadOnlyMailbox mailbox_;
  ShellyReadOnlyHttp http_;
  const bool valid_;
  TaskHandle_t task_{};
};

} // namespace growbox::app::climate_io::runtime
