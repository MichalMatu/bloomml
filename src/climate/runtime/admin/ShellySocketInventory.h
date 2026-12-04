#pragma once

#include "climate/runtime/admin/SocketApi.h"
#include "climate/runtime/network/ShellyCommissioningConfig.h"

#include <cstdio>

namespace growbox::app::climate_io::runtime::admin {

// Boot-time only, before any HTTP request. IDs are stable for the explicit
// endpoint mapping; MAC/IP addresses and climate roles never become UI IDs.
// No inventory is generated from discovery or from invalid configuration.
inline bool populateShellySockets(SocketApi& inventory,
                                  const ShellyCommissioningConfig& config) noexcept {
  if (!inventory.empty() || !config.valid())
    return false;
  std::size_t actuators = 0U;
  for (std::size_t i = 0U; i < config.targets.count; ++i)
    if (config.targets.locations[i].channel.actuator)
      ++actuators;
  if (actuators == 0U || actuators > SocketApi::kCapacity)
    return false;
  for (std::size_t i = 0U; i < config.targets.count; ++i) {
    if (!config.targets.locations[i].channel.actuator)
      continue;
    char id[16]{};
    const int size = std::snprintf(id, sizeof(id), "shelly-%u",
                                   static_cast<unsigned>(config.endpoints[i]));
    if (size <= 0 || static_cast<std::size_t>(size) >= sizeof(id) ||
        !inventory.add(config.endpoints[i], id, SocketTransport::Shelly))
      return false;
  }
  return true;
}

} // namespace growbox::app::climate_io::runtime::admin
