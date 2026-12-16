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

// Ordered exact comparison of canonical inventory fields, not struct padding.
inline bool sameNeutralInventory(const ::growbox::ipo::Inventory& a,
                                 const ::growbox::ipo::Inventory& b) noexcept {
  using namespace ::growbox::ipo;
  if (validateInventory(a) != GraphStatus::Ok || validateInventory(b) != GraphStatus::Ok ||
      a.device_count != b.device_count || a.signal_count != b.signal_count ||
      a.actuator_count != b.actuator_count)
    return false;
  for (std::size_t i = 0; i < a.device_count; ++i) {
    const auto& x = a.devices[i];
    const auto& y = b.devices[i];
    if (x.id != y.id || x.driver != y.driver || x.physical_locator != y.physical_locator ||
        x.enabled != y.enabled || !(x.rf433 == y.rf433))
      return false;
  }
  for (std::size_t i = 0; i < a.signal_count; ++i) {
    const auto& x = a.signals[i];
    const auto& y = b.signals[i];
    if (x.role != y.role || x.device_id != y.device_id || x.channel != y.channel ||
        x.priority != y.priority)
      return false;
  }
  for (std::size_t i = 0; i < a.actuator_count; ++i) {
    const auto& x = a.actuators[i];
    const auto& y = b.actuators[i];
    if (x.id != y.id || x.device_id != y.device_id || x.channel != y.channel || x.role != y.role ||
        x.safe_off != y.safe_off || x.min_on_ms != y.min_on_ms || x.min_off_ms != y.min_off_ms)
      return false;
  }
  return true;
}

inline NeutralCompilation compileNeutralProfile(const NeutralClimateProfile& profile) noexcept {
  ::growbox::ipo::OutputPlan plan{};
  const auto status = validateNeutralProfile(profile.inventory, profile.schedule, plan);
  if (status != NeutralProfileStatus::Ok)
    return {status, plan, {}};
  return {status, plan, profile};
}

} // namespace growbox::app::climate_io::runtime::profile
