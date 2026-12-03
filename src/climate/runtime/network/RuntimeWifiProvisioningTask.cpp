#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"

namespace growbox::app::climate_io::runtime {

bool RuntimeWifiProvisioningTask::begin() noexcept {
  if (task_)
    return false;
  return xTaskCreate(entry, "wifi_provision", 8192U, this, tskIDLE_PRIORITY + 1U, &task_) == pdPASS;
}

bool RuntimeWifiProvisioningTask::submit(const RuntimeWifiConfig& config) noexcept {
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
  vTaskDelete(nullptr);
}

} // namespace growbox::app::climate_io::runtime
