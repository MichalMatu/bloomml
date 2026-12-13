#pragma once

#include "climate/runtime/profile/NeutralClimateProfileCore.h"
#include "climate/runtime/profile/ShellyProfileBindings.h"
#include <optional>

namespace growbox::app::climate_io::runtime::profile {

class AsyncOnlyOutputRoute final : public output::OutputTransport {
public:
  output::TxResult send(const output::OutputCommand&) noexcept override {
    return {output::TransportStatus::NotAttempted, output::TransportError::Unavailable};
  }
};

enum class RuntimeEquipmentStatus : std::uint8_t {
  Ok,
  InvalidNeutralProfile,
  Empty,
  InvalidCatalog,
  MissingAdapter,
  MeterOnly,
  InvalidEquipment,
  InvalidShellyBinding
};

struct RuntimeEquipmentCandidate {
  RuntimeEquipmentStatus status = RuntimeEquipmentStatus::InvalidNeutralProfile;
  std::optional<output::ConfiguredOutputEquipment> equipment{};
  ShellyCommissioningConfig shelly{};
  bool valid() const noexcept {
    return status == RuntimeEquipmentStatus::Ok && equipment && equipment->valid();
  }
};

// Preparation only: no mutation, no new registry, no NVS or transport I/O.
// rf_catalog refers to existing hardware presets; provisioned is the existing
// owner's qualified identity/endpoint mapping. A draft location cannot grant
// actuator admission. Adapter objects must outlive the resulting equipment.
inline RuntimeEquipmentCandidate
prepareRuntimeEquipment(const NeutralClimateProfile& draft,
                        const output::ConfiguredOutputEquipment::Bindings& rf_catalog,
                        std::size_t rf_count, const ShellyCommissioningConfig& provisioned,
                        AsyncOnlyOutputRoute& async_route) noexcept {
  using namespace ::growbox::ipo;
  const auto reject = [](RuntimeEquipmentStatus status) {
    RuntimeEquipmentCandidate result{};
    result.status = status;
    return result;
  };
  const auto compilation = compileNeutralProfile(draft);
  if (!compilation.valid())
    return reject(RuntimeEquipmentStatus::InvalidNeutralProfile);
  if (!compilation.output_plan.count)
    return reject(RuntimeEquipmentStatus::Empty);
  if (rf_count > rf_catalog.size() || (provisioned.targets.count && !provisioned.valid()))
    return reject(RuntimeEquipmentStatus::InvalidCatalog);
  for (std::size_t i = 0U; i < rf_count; ++i) {
    const auto& a = rf_catalog[i];
    if (a.driver != Driver::Rf433BinarySocket || !a.adapter || a.adapter == &async_route ||
        !output::isValidOutputEndpoint(a.endpoint) ||
        !output::isValidOutputEndpoint(a.adapter_endpoint))
      return reject(RuntimeEquipmentStatus::InvalidCatalog);
    for (std::size_t j = 0U; j < i; ++j) {
      const auto& b = rf_catalog[j];
      if (a.locator == b.locator || a.endpoint == b.endpoint ||
          (a.adapter == b.adapter && a.adapter_endpoint == b.adapter_endpoint))
        return reject(RuntimeEquipmentStatus::InvalidCatalog);
    }
    for (std::size_t j = 0U; j < provisioned.targets.count; ++j)
      if (a.endpoint == provisioned.endpoints[j])
        return reject(RuntimeEquipmentStatus::InvalidCatalog);
  }
  output::ConfiguredOutputEquipment::Bindings bindings{};
  std::size_t count = 0U;
  for (std::size_t i = 0U; i < compilation.output_plan.count; ++i) {
    const auto& entry = compilation.output_plan.entries[i];
    if (entry.driver == Driver::Rf433BinarySocket) {
      const output::OutputAdapterBinding* found = nullptr;
      for (std::size_t j = 0U; j < rf_count; ++j)
        if (rf_catalog[j].locator == entry.physical_locator)
          found = &rf_catalog[j];
      if (!found)
        return reject(RuntimeEquipmentStatus::MissingAdapter);
      bindings[count++] = *found;
      continue;
    }
    if (entry.driver != Driver::ShellySwitchMeter)
      return reject(RuntimeEquipmentStatus::MissingAdapter);
    ShellyLocator locator{};
    if (!decodeShellyLocator(entry.physical_locator, locator))
      return reject(RuntimeEquipmentStatus::InvalidShellyBinding);
    std::size_t selected = provisioned.targets.count;
    for (std::size_t j = 0U; j < provisioned.targets.count; ++j) {
      const auto& location = provisioned.targets.locations[j];
      if (location.ipv4 == locator.ipv4 && location.channel.component == locator.component)
        selected = j;
    }
    if (selected == provisioned.targets.count)
      return reject(RuntimeEquipmentStatus::MissingAdapter);
    if (!provisioned.targets.locations[selected].channel.actuator)
      return reject(RuntimeEquipmentStatus::MeterOnly);
    const auto endpoint = provisioned.endpoints[selected];
    bindings[count++] = {entry.driver, entry.physical_locator, endpoint, endpoint, &async_route};
  }
  RuntimeEquipmentCandidate candidate{};
  candidate.equipment.emplace(compilation.profile.inventory, bindings, count);
  if (!candidate.equipment->valid())
    return reject(RuntimeEquipmentStatus::InvalidEquipment);
  if (projectShellyProfileBindings(*candidate.equipment, provisioned.targets, candidate.shelly) !=
      ShellyProfileBindingStatus::Ok)
    return reject(RuntimeEquipmentStatus::InvalidShellyBinding);
  candidate.status = RuntimeEquipmentStatus::Ok;
  return candidate;
}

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
