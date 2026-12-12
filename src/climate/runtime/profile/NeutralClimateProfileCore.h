#pragma once

#include "IpoOutputPlan.h"
#include "climate/runtime/schedule/RuntimeScheduleProfile.h"

namespace growbox::app::climate_io::runtime::profile {

// Offline configuration only. No process wiring, transport, mutable runtime
// state, board admission, active profile or ML authority.
struct NeutralClimateProfile {
  ::growbox::ipo::Inventory inventory{};
  RuntimeScheduleSettings schedule{};
  bool temperature_enabled{false};
  bool humidity_enabled{false};
  std::uint32_t source_generation{0U}; // zero for a new draft
};

enum class NeutralProfileStatus : std::uint8_t {
  Ok,
  InvalidInventory,
  InvalidSchedule,
  InvalidLegacyGraph,
  InvalidGeneration,
  UnsupportedEquipment,
  DuplicateProcess,
  UnsupportedProcess,
  AmbiguousRoute,
  ConflictingGoal,
  ConflictingAvailability
};

struct NeutralCompilation {
  NeutralProfileStatus status{NeutralProfileStatus::InvalidInventory};
  ::growbox::ipo::OutputPlan output_plan{};
  NeutralClimateProfile profile{};
  bool valid() const noexcept {
    return status == NeutralProfileStatus::Ok;
  }
};

// Reuse the bounded inventory and existing semantic output plan. Empty or
// incomplete inventories are valid drafts; configured roles are not evidence
// of an admitted adapter, fresh measurement, or an executable action.
inline NeutralProfileStatus validateNeutralProfile(const ::growbox::ipo::Inventory& inventory,
                                                   const RuntimeScheduleSettings& schedule,
                                                   ::growbox::ipo::OutputPlan& plan) noexcept {
  using namespace ::growbox::ipo;
  plan = {};
  if (validateInventory(inventory) != GraphStatus::Ok)
    return NeutralProfileStatus::InvalidInventory;
  // Backups must be distinct physical sources.
  for (std::size_t i = 0; i < inventory.signal_count; ++i)
    for (std::size_t j = 0; j < i; ++j) {
      const auto& a = inventory.signals[i];
      const auto& b = inventory.signals[j];
      if (a.role == b.role && a.device_id == b.device_id && a.channel == b.channel)
        return NeutralProfileStatus::InvalidInventory;
    }
  if (!validateRuntimeScheduleProfile(schedule))
    return NeutralProfileStatus::InvalidSchedule;
  plan = buildOutputPlan(inventory);
  return plan.valid() ? NeutralProfileStatus::Ok : NeutralProfileStatus::UnsupportedEquipment;
}

inline NeutralCompilation compileNeutralProfile(const NeutralClimateProfile& profile) noexcept {
  ::growbox::ipo::OutputPlan plan{};
  const auto status = validateNeutralProfile(profile.inventory, profile.schedule, plan);
  if (status != NeutralProfileStatus::Ok)
    return {status, plan, {}};
  return {status, plan, profile};
}

} // namespace growbox::app::climate_io::runtime::profile
