#pragma once

#include "climate/runtime/profile/ShellyProfileBindings.h"

namespace growbox::app::climate_io::runtime::profile {

// The activation owner calls this after verified quiescence. It projects
// from the one configured equipment registry into the existing worker owner;
// no independent endpoint allocation and no implicit physical admission.
template <typename WorkerOwner>
bool applyShellyRuntimeBindings(WorkerOwner& owner,
                                const output::ConfiguredOutputEquipment& equipment,
                                const ShellyReadOnlyTargets& identities) noexcept {
  ShellyCommissioningConfig candidate{};
  if (projectShellyProfileBindings(equipment, identities, candidate) !=
      ShellyProfileBindingStatus::Ok)
    return false;
  return owner.rebind(candidate);
}

} // namespace growbox::app::climate_io::runtime::profile
