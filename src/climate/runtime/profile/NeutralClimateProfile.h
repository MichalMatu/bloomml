#pragma once

#include "IpoOutputPlan.h"
#include "climate/runtime/profile/IpoProfileWire.h"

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
inline NeutralCompilation compileNeutralProfile(const NeutralClimateProfile& profile) noexcept {
  using namespace ::growbox::ipo;
  if (validateInventory(profile.inventory) != GraphStatus::Ok)
    return {};
  // Backups must be distinct physical sources, not repeated references to
  // the same device/channel under different priorities.
  const auto& inventory = profile.inventory;
  for (std::size_t i = 0; i < inventory.signal_count; ++i)
    for (std::size_t j = 0; j < i; ++j) {
      const auto& a = inventory.signals[i];
      const auto& b = inventory.signals[j];
      if (a.role == b.role && a.device_id == b.device_id && a.channel == b.channel)
        return {};
    }
  if (!validateRuntimeScheduleProfile(profile.schedule))
    return {NeutralProfileStatus::InvalidSchedule, {}};
  const auto plan = buildOutputPlan(profile.inventory);
  if (!plan.valid())
    return {NeutralProfileStatus::UnsupportedEquipment, plan};
  return {NeutralProfileStatus::Ok, plan, profile};
}

struct NeutralMigration {
  NeutralProfileStatus status{NeutralProfileStatus::InvalidLegacyGraph};
  NeutralClimateProfile profile{};
  bool valid() const noexcept {
    return status == NeutralProfileStatus::Ok;
  }
};

namespace detail {
inline const ::growbox::ipo::Process* findProcessKind(const ::growbox::ipo::Graph& graph,
                                                      ::growbox::ipo::ProcessKind kind) noexcept {
  for (std::size_t i = 0; i < graph.process_count; ++i)
    if (graph.processes[i].kind == kind)
      return &graph.processes[i];
  return nullptr;
}

// Every compatible role must have exactly the legacy edge for a declared
// process. validateGraph already rejects unknown, duplicate or wrong edges.
// A missing edge could be intentional inhibition: never silently add it.
inline bool hasCanonicalRoutes(const ::growbox::ipo::Graph& graph,
                               const ::growbox::ipo::Process& process) noexcept {
  using namespace ::growbox::ipo;
  for (std::size_t i = 0; i < graph.actuator_count; ++i) {
    const auto& actuator = graph.actuators[i];
    for (unsigned e = 0; e <= static_cast<unsigned>(Effect::Irrigate); ++e) {
      const auto effect = static_cast<Effect>(e);
      if (!permitted(process.kind, effect) || !matches(effect, actuator.role))
        continue;
      bool found = false;
      for (std::size_t j = 0; j < graph.link_count; ++j) {
        const auto& link = graph.links[j];
        if (link.process_id == process.id && link.actuator_id == actuator.id &&
            link.effect == effect)
          found = true;
      }
      if (!found)
        return false;
    }
  }
  return true;
}
} // namespace detail

// Deterministic projection of a typed legacy snapshot, not an in-place
// conversion of the wire format or a grant of storage/activation authority.
// Keep the original legacy document for roundtrip and rollback.
inline NeutralCompilation compileLegacyClimateProfile(const DurableIpoProfile& legacy) noexcept {
  using namespace ::growbox::ipo;
  const auto reject = [](NeutralProfileStatus status) {
    return NeutralCompilation{status, {}, {}};
  };
  if (legacy.generation == 0U)
    return reject(NeutralProfileStatus::InvalidGeneration);
  const auto& graph = legacy.graph;
  if (validateGraph(graph) != GraphStatus::Ok)
    return reject(NeutralProfileStatus::InvalidLegacyGraph);
  NeutralClimateProfile profile{};
  profile.inventory = graph;
  profile.schedule = legacy.schedule;
  profile.source_generation = legacy.generation;
  auto compiled = compileNeutralProfile(profile);
  if (!compiled.valid())
    return reject(compiled.status);
  const auto& plan = compiled.output_plan;
  if (legacy.schedule.exhaust_fan_available != (plan.find(OutputRole::Exhaust) != nullptr) ||
      legacy.schedule.humidifier_available != (plan.find(OutputRole::Humidifier) != nullptr))
    return reject(NeutralProfileStatus::ConflictingAvailability);
  for (std::size_t i = 0; i < graph.process_count; ++i) {
    const auto& process = graph.processes[i];
    if (process.kind == ProcessKind::Circulation || process.kind == ProcessKind::Irrigation)
      return reject(NeutralProfileStatus::UnsupportedProcess);
    for (std::size_t j = 0; j < i; ++j)
      if (graph.processes[j].kind == process.kind)
        return reject(NeutralProfileStatus::DuplicateProcess);
    if (!detail::hasCanonicalRoutes(graph, process))
      return reject(NeutralProfileStatus::AmbiguousRoute);
  }
  const auto enabled = [&](ProcessKind kind) {
    const auto* process = detail::findProcessKind(graph, kind);
    return process && process->enabled;
  };
  profile.temperature_enabled = enabled(ProcessKind::Temperature);
  profile.humidity_enabled = enabled(ProcessKind::Humidity);
  const bool co2_goal = profile.schedule.day.co2_enabled || profile.schedule.night.co2_enabled;
  const auto* co2 = detail::findProcessKind(graph, ProcessKind::Co2Target);
  // Mint permits a CO2 target for diagnostics without a doser or a CO2 process.
  // A doser with an enabled target but no process would expand legacy routing.
  if ((co2 && co2->enabled != co2_goal) || (!co2 && co2_goal && plan.find(OutputRole::Co2Doser)))
    return reject(NeutralProfileStatus::ConflictingGoal);
  // Light remains a separately scheduled role, not a seventh ML output.
  if (enabled(ProcessKind::LightSchedule) != (plan.find(OutputRole::Light) != nullptr))
    return reject(NeutralProfileStatus::ConflictingGoal);
  compiled.profile = profile;
  return compiled;
}

inline NeutralMigration migrateLegacyClimateProfile(const DurableIpoProfile& legacy) noexcept {
  const auto compiled = compileLegacyClimateProfile(legacy);
  return {compiled.status, compiled.profile};
}

// Only caller-supplied configured/available capabilities can reach the
// existing controller. Structural role presence is an upper bound, not an ACK.
inline bool projectNeutralSchedule(const NeutralCompilation& compiled, std::uint8_t hour,
                                   const ::growbox::climate::ClimateCapabilities& available,
                                   ClimateScheduleConfigSnapshot& output) noexcept {
  using ::growbox::ipo::OutputRole;
  output = {};
  const auto& profile = compiled.profile;
  if (!compiled.valid() || !projectRuntimeScheduleSettings(hour, profile.schedule, output))
    return false;
  output.targets.temperature_enabled = profile.temperature_enabled;
  output.targets.humidity_enabled = profile.humidity_enabled;
  const auto& plan = compiled.output_plan;
  output.capabilities.heater = available.heater && plan.find(OutputRole::Heater);
  output.capabilities.cooler = available.cooler && plan.find(OutputRole::Cooler);
  output.capabilities.exhaust_fan = available.exhaust_fan && plan.find(OutputRole::Exhaust);
  output.capabilities.humidifier = available.humidifier && plan.find(OutputRole::Humidifier);
  output.capabilities.dehumidifier = available.dehumidifier && plan.find(OutputRole::Dehumidifier);
  output.capabilities.co2_doser = available.co2_doser && plan.find(OutputRole::Co2Doser);
  if (!plan.find(OutputRole::Light))
    output.schedule.light_level = 0.0F;
  return true;
}
} // namespace growbox::app::climate_io::runtime::profile
