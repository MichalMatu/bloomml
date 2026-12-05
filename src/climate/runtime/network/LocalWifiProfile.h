#pragma once

#include "climate/runtime/network/RuntimeWifiConfig.h"

namespace growbox::app::climate_io::runtime {

enum class LocalWifiMode : std::uint8_t { Ap = 1U, Sta = 2U, ApSta = 3U };

struct LocalWifiProfile {
  LocalWifiMode mode{LocalWifiMode::Ap};
  RuntimeWifiConfig station{};
};

// AP credentials are unique to this device, supplied through physical
// commissioning. No shared or open AP is admissible.
inline bool validLocalSetupAp(const RuntimeWifiConfig& config) noexcept {
  return validRuntimeWifiConfig(config) && config.password_length >= 16U;
}

inline bool validLocalWifiMode(LocalWifiMode mode) noexcept {
  return mode == LocalWifiMode::Ap || mode == LocalWifiMode::Sta || mode == LocalWifiMode::ApSta;
}

inline bool validLocalWifiProfile(const LocalWifiProfile& profile) noexcept {
  if (!validLocalWifiMode(profile.mode))
    return false;
  return profile.mode == LocalWifiMode::Ap || validRuntimeWifiConfig(profile.station);
}

// Keep the protected recovery AP during an association attempt, including
// the first boot of a saved STA profile. The runtime owner switches to STA
// only after actual IP readiness; reconnect uses the same policy.
inline LocalWifiMode effectiveLocalWifiMode(const LocalWifiProfile& profile,
                                            bool station_ready) noexcept {
  if (!validLocalWifiProfile(profile) || profile.mode == LocalWifiMode::Ap)
    return LocalWifiMode::Ap;
  return profile.mode == LocalWifiMode::Sta && station_ready ? LocalWifiMode::Sta
                                                             : LocalWifiMode::ApSta;
}

inline const char* localWifiModeName(LocalWifiMode mode) noexcept {
  switch (mode) {
  case LocalWifiMode::Ap:
    return "ap";
  case LocalWifiMode::Sta:
    return "sta";
  case LocalWifiMode::ApSta:
    return "ap_sta";
  }
  return nullptr;
}

} // namespace growbox::app::climate_io::runtime
