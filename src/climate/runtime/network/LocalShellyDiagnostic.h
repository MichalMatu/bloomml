#pragma once

#include "climate/runtime/network/ShellyDiagnosticPass.h"
#include "climate/runtime/network/ShellyReadOnlyWorker.h"

#include <esp_log.h>

namespace growbox::app::climate_io::runtime {

// One explicit observation pass. No output authority or blocking HTTP on the control tick.
class LocalShellyDiagnostic final {
public:
  explicit LocalShellyDiagnostic(ShellyReadOnlyTargets targets) noexcept
      : pass_(targets), count_(targets.count) {}

  void tick(std::uint64_t now, WifiReadiness wifi) noexcept {
    if (!started_) {
      if (!wifi.ready || wifi.generation == 0U)
        return;
      started_ = true;
      (void)pass_.start(now, wifi);
    }
    pass_.tick(now, wifi);
    for (std::size_t i = 0; i < count_ && i < reported_.size(); ++i) {
      ShellyDiagnosticPass<ShellyReadOnlyWorker>::ChannelResult result{};
      if (reported_[i] || !pass_.readResult(i, now, wifi, result))
        continue;
      if (result.state != ShellyProbeState::Completed && result.state != ShellyProbeState::Failed &&
          result.state != ShellyProbeState::Expired)
        continue;
      reported_[i] = true;
      ESP_LOGI("shelly_diag",
               "channel=%u state=%u available=%u output=%u has_power=%u power_w=%.3f failure=%u",
               static_cast<unsigned>(i), static_cast<unsigned>(result.state),
               result.status.available, result.status.output, result.status.has_power,
               static_cast<double>(result.status.power_w),
               static_cast<unsigned>(result.diagnostic.failure));
    }
  }

private:
  ShellyDiagnosticPass<ShellyReadOnlyWorker> pass_;
  const std::size_t count_;
  std::array<bool, ShellyReadOnlyTargets::kCapacity> reported_{};
  bool started_{};
};

} // namespace growbox::app::climate_io::runtime
