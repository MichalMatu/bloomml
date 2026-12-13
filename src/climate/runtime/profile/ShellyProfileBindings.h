#pragma once

#include "IpoShellyLocator.h"
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/runtime/network/ShellyCommissioningConfig.h"

namespace growbox::app::climate_io::runtime::profile {

enum class ShellyProfileBindingStatus : std::uint8_t {
  Ok,
  InvalidEquipment,
  InvalidLocation,
  MissingIdentity,
  MeterOnly,
  Capacity,
  ConflictingIdentity
};

// Prepare the existing worker/adapter config from the existing equipment.
// Provisioned identities must come from an explicitly trusted source; the
// projection itself neither contacts devices nor grants commissioning authority.
// A location alone, draft role or a successful meter read cannot grant writes.
inline ShellyProfileBindingStatus
projectShellyProfileBindings(const output::ConfiguredOutputEquipment& equipment,
                             const ShellyReadOnlyTargets& provisioned,
                             ShellyCommissioningConfig& result) noexcept {
  using namespace ::growbox::ipo;
  result = {};
  if (!equipment.valid())
    return ShellyProfileBindingStatus::InvalidEquipment;
  ShellyCommissioningConfig candidate{};
  const auto& policy = equipment.policy();
  for (std::size_t i = 0U; i < policy.count; ++i) {
    const auto endpoint = policy.endpoints[i].endpoint;
    const auto* configured = equipment.configured(endpoint);
    if (!configured)
      return ShellyProfileBindingStatus::InvalidEquipment;
    if (configured->driver != Driver::ShellySwitchMeter)
      continue;
    if (candidate.targets.count >= candidate.targets.locations.size())
      return ShellyProfileBindingStatus::Capacity;
    ShellyLocator locator{};
    if (!decodeShellyLocator(configured->physical_locator, locator))
      return ShellyProfileBindingStatus::InvalidLocation;
    if (!provisioned.valid())
      return ShellyProfileBindingStatus::MissingIdentity;
    const ShellyReadOnlyLocation* found = nullptr;
    for (std::size_t j = 0U; j < provisioned.count; ++j) {
      const auto& item = provisioned.locations[j];
      if (item.ipv4 == locator.ipv4 && item.channel.component == locator.component)
        found = &item;
    }
    if (!found)
      return ShellyProfileBindingStatus::MissingIdentity;
    if (!found->channel.actuator)
      return ShellyProfileBindingStatus::MeterOnly;
    const auto slot = candidate.targets.count++;
    candidate.targets.locations[slot] = *found;
    candidate.endpoints[slot] = endpoint;
  }
  if (candidate.targets.count && !candidate.valid())
    return ShellyProfileBindingStatus::ConflictingIdentity;
  result = candidate;
  return ShellyProfileBindingStatus::Ok;
}

} // namespace growbox::app::climate_io::runtime::profile
