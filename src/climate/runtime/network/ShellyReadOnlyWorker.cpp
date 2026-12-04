#include "climate/runtime/network/ShellyReadOnlyWorker.h"

#include "climate/runtime/network/ShellyDiagnosticPass.h"

#include <esp_timer.h>

namespace growbox::app::climate_io::runtime {

std::uint64_t ShellyReadOnlyWorker::nowMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}

bool ShellyReadOnlyWorker::begin() noexcept {
  if (task_ || !valid_)
    return false;
  // ESP-IDF task stack argument is in bytes. Budget must be measured on board.
  return xTaskCreate(entry, "shelly_ro", 8192U, this, tskIDLE_PRIORITY + 1U, &task_) == pdPASS;
}

bool ShellyReadOnlyWorker::submit(const output::ShellyRpcRequest& request,
                                  std::uint64_t deadline_ms) noexcept {
  if (!task_ || !mailbox_.submit(request, nowMs(), deadline_ms))
    return false;
  xTaskNotifyGive(task_);
  return true;
}

bool ShellyReadOnlyWorker::poll(output::ShellyRpcResponse& response,
                                ShellyReadOnlyDiagnostic* diagnostic) noexcept {
  return mailbox_.poll(nowMs(), response, diagnostic);
}

void ShellyReadOnlyWorker::entry(void* context) noexcept {
  auto& self = *static_cast<ShellyReadOnlyWorker*>(context);
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    self.mailbox_.workOnceDetailed(nowMs, [&self](const auto& request, auto& response) {
      return self.http_.exchangeDetailed(request, response);
    });
  }
}

// Compile the actual worker specialization without creating a runtime instance.
template class ShellyDiagnosticPass<ShellyReadOnlyWorker>;

} // namespace growbox::app::climate_io::runtime
