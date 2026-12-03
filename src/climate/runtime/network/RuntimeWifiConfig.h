#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace growbox::app::climate_io::runtime {

// Operator-provisioned, RAM-only credentials. No values are embedded in
// the firmware, IPO profile, telemetry, or Git repository.
struct RuntimeWifiConfig {
  std::array<std::uint8_t, 32U> ssid{};
  std::array<std::uint8_t, 64U> password{};
  std::size_t ssid_length{};
  std::size_t password_length{};
};

inline bool validRuntimeWifiConfig(const RuntimeWifiConfig& config) noexcept {
  if (config.ssid_length == 0U || config.ssid_length > config.ssid.size() ||
      config.password_length < 8U || config.password_length > 63U)
    return false;
  for (std::size_t i = 0; i < config.ssid_length; ++i)
    if (config.ssid[i] == 0U)
      return false;
  for (std::size_t i = 0; i < config.password_length; ++i)
    if (config.password[i] < 32U || config.password[i] > 126U)
      return false;
  return true;
}

} // namespace growbox::app::climate_io::runtime
