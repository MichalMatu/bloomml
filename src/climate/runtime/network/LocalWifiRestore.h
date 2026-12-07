#pragma once

#include "climate/runtime/network/LocalWifiProfile.h"
#include "climate/runtime/network/WifiReadinessState.h"

namespace growbox::app::climate_io::runtime {

// Owner-task-only recovery. No credentials, allocation, or second radio owner.
// Separate reapplication from waiting for new IP; never trust a matching SSID
// left behind by a failed candidate. Tick cadence is the owner's one-second loop.
class LocalWifiRestore final {
public:
  bool pending() const noexcept {
    return pending_;
  }
  void clear() noexcept {
    *this = {};
  }
  void begin() noexcept {
    clear();
    pending_ = true;
  }

  template <typename Station> void step(Station& station, const LocalWifiProfile& saved) noexcept {
    if (!pending_)
      return;
    if (waiting_) {
      const auto sta = station.readiness();
      if (saved.mode == LocalWifiMode::Ap ? station.apReadiness().ready && !sta.ready
                                          : sta.ready && sta.generation > baseline_ &&
                                                station.matchesLocalStation(saved.station)) {
        clear();
        return;
      }
      if (++ticks_ < 30U)
        return;
      waiting_ = false;
      ticks_ = 0U;
      // A completed wait can retry immediately, after the bounded 30 ticks.
    } else if (ticks_ != 0U && --ticks_ != 0U) {
      return;
    }
    baseline_ = station.readiness().generation;
    if (!station.applyLocal(saved)) {
      ticks_ = 10U;
      return;
    }
    waiting_ = true;
    ticks_ = 0U;
  }

private:
  bool pending_{};
  bool waiting_{};
  unsigned ticks_{};
  std::uint32_t baseline_{};
};

} // namespace growbox::app::climate_io::runtime
