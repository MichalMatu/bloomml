#pragma once

#include "climate/output/transport/ShellyMaintenanceAdapter.h"
#include "climate/runtime/network/ShellyReadOnlyHttp.h"

namespace growbox::app::climate_io::runtime {

// One explicit inventory supplies the same channel identity to the RPC
// worker and maintenance adapter. Configuration is not live device evidence.
struct ShellyCommissioningConfig {
  ShellyReadOnlyTargets targets{};
  std::array<output::OutputEndpointId, ShellyReadOnlyTargets::kCapacity> endpoints{};

  bool valid() const noexcept {
    if (!targets.valid())
      return false;
    for (std::size_t i = 0U; i < targets.count; ++i) {
      if (!output::isValidOutputEndpoint(endpoints[i]))
        return false;
      for (std::size_t j = 0U; j < i; ++j)
        if (endpoints[i] == endpoints[j])
          return false;
    }
    return true;
  }

  output::ShellyMaintenanceAdapter::Bindings bindings() const noexcept {
    output::ShellyMaintenanceAdapter::Bindings result{};
    if (!valid())
      return result;
    for (std::size_t i = 0U; i < targets.count; ++i)
      result[i] = {endpoints[i], targets.locations[i].channel};
    return result;
  }
};

static_assert(ShellyReadOnlyTargets::kCapacity == output::ShellyMaintenanceAdapter::kCapacity);

} // namespace growbox::app::climate_io::runtime
