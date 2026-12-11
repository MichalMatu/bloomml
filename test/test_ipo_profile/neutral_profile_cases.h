#pragma once

#include "IpoInputReadingRegistry.h"
#include "climate/runtime/profile/NeutralClimateProfile.h"
#include <cassert>

namespace bloomml::neutral_tests {
namespace ipo = growbox::ipo;
namespace profile = growbox::app::climate_io::runtime::profile;
namespace runtime = growbox::app::climate_io::runtime;
namespace io = growbox::app::climate_io;
namespace climate = growbox::climate;

inline void run() {
  using Status = profile::NeutralProfileStatus;
  profile::NeutralClimateProfile p{};
  auto compiled = profile::compileNeutralProfile(p);
  assert(compiled.valid() && compiled.output_plan.count == 0U);
  io::ClimateScheduleConfigSnapshot projection{};
  const climate::ClimateCapabilities all{true, true, true, true, true, true};
  assert(profile::projectNeutralSchedule(compiled, 12U, all, projection));
  assert(!projection.targets.temperature_enabled && !projection.targets.humidity_enabled);
  assert(!projection.capabilities.exhaust_fan && !projection.capabilities.heater);
  assert(projection.schedule.light_level == 0.0F);
  // T-only and exhaust, then backup source. No fictitious humidity.
  p.temperature_enabled = true;
  auto& inv = p.inventory;
  inv.devices[inv.device_count++] = {1U, ipo::Driver::Tp357, 1U, true};
  inv.devices[inv.device_count++] = {2U, ipo::Driver::Xiaomi, 2U, true};
  inv.devices[inv.device_count++] = {3U, ipo::Driver::GpioRelay, 3U, true};
  inv.signals[inv.signal_count++] = {ipo::SignalRole::InsideTemperature, 1U,
                                     ipo::Channel::Temperature, 0U};
  inv.signals[inv.signal_count++] = {ipo::SignalRole::InsideTemperature, 2U,
                                     ipo::Channel::Temperature, 1U};
  inv.actuators[inv.actuator_count++] = {
      41U, 3U, ipo::Channel::Switch, ipo::OutputRole::Exhaust, true, 1200U, 1300U};
  compiled = profile::compileNeutralProfile(p);
  assert(compiled.valid());
  auto duplicate_source = p;
  duplicate_source.inventory.signals[1].device_id = 1U;
  assert(profile::compileNeutralProfile(duplicate_source).status == Status::InvalidInventory);
  auto duplicate_priority = p;
  duplicate_priority.inventory.signals[1].priority = 0U;
  assert(profile::compileNeutralProfile(duplicate_priority).status == Status::InvalidInventory);
  const auto* fan = compiled.output_plan.find(ipo::OutputRole::Exhaust);
  assert(fan && fan->endpoint == 41U && fan->min_on_ms == 1200U && fan->min_off_ms == 1300U);
  assert(profile::projectNeutralSchedule(compiled, 12U, all, projection));
  assert(projection.targets.temperature_enabled && !projection.targets.humidity_enabled);
  assert(projection.capabilities.exhaust_fan && !projection.capabilities.humidifier);
  assert(profile::projectNeutralSchedule(compiled, 12U, {}, projection));
  assert(!projection.capabilities.exhaust_fan);
  ipo::InputReadingRegistry readings(inv);
  assert(readings.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Temperature, 24.0, 31000U, true));
  assert(readings.recordFor(ipo::Driver::Xiaomi, 2U, ipo::Channel::Temperature, 25.0, 10U, true));
  const auto selected = readings.select(ipo::SignalRole::InsideTemperature, 30000U);
  assert(selected.usable() && selected.device_id == 2U && selected.fallback);
  assert(selected.age_ms == 10U && selected.stale_sources == 1U);
  assert(readings.select(ipo::SignalRole::InsideHumidity, 30000U).status ==
         ipo::SignalSelectionStatus::MissingRole);
  // Legacy exact Mint wire remains unchanged, including diagnostic-only CO2.
  profile::DurableIpoProfile legacy{};
  legacy.graph = ipo::makeCrowPanelMintReferenceGraph();
  legacy.schedule.day.co2_enabled = true;
  legacy.schedule.day.co2_ppm = 900.0F;
  legacy.generation = 17U;
  profile::EncodedIpoProfile wire{}, reencoded{};
  assert(profile::encodeIpoProfile(legacy, wire) == profile::IpoProfileCodecStatus::Ok);
  profile::DurableIpoProfile decoded{};
  assert(profile::decodeIpoProfile(wire.bytes.data(), wire.size, decoded) ==
         profile::IpoProfileCodecStatus::Ok);
  const auto migrated = profile::migrateLegacyClimateProfile(decoded);
  assert(migrated.valid() && migrated.profile.source_generation == 17U);
  assert(migrated.profile.temperature_enabled && migrated.profile.humidity_enabled);
  assert(migrated.profile.schedule.day.co2_enabled && !migrated.profile.schedule.night.co2_enabled);
  assert(profile::encodeIpoProfile(decoded, reencoded) == profile::IpoProfileCodecStatus::Ok);
  assert(reencoded.size == wire.size && reencoded.bytes == wire.bytes);
  assert(ipo::assessCrowPanelReference(decoded.graph).matches_compiled_board);
  assert(!ipo::assessCrowPanelReference(decoded.graph).apply_authorized);
  auto bad = legacy;
  --bad.graph.link_count; // missing scheduled light edge
  assert(profile::migrateLegacyClimateProfile(bad).status == Status::AmbiguousRoute);
  bad = legacy;
  bad.graph.processes[bad.graph.process_count++] = {800U, ipo::ProcessKind::Temperature, true};
  assert(profile::migrateLegacyClimateProfile(bad).status == Status::DuplicateProcess);
  bad = legacy;
  bad.schedule.humidifier_available = false;
  assert(profile::migrateLegacyClimateProfile(bad).status == Status::ConflictingAvailability);
  bad = legacy;
  bad.graph.processes[0].enabled = false;
  const auto partial = profile::migrateLegacyClimateProfile(bad);
  assert(partial.valid() && !partial.profile.temperature_enabled &&
         partial.profile.humidity_enabled);
  assert(!ipo::assessCrowPanelReference(bad.graph).matches_compiled_board);
  p.inventory.devices[p.inventory.device_count++] = {4U, ipo::Driver::GpioRelay, 4U, true};
  p.inventory.actuators[p.inventory.actuator_count++] = {
      42U, 4U, ipo::Channel::Switch, ipo::OutputRole::Exhaust, true, 1U, 1U};
  assert(profile::compileNeutralProfile(p).status == Status::UnsupportedEquipment);
  p.inventory.actuators[1].role = ipo::OutputRole::IrrigationPump;
  assert(profile::compileNeutralProfile(p).status == Status::UnsupportedEquipment);
}
} // namespace bloomml::neutral_tests
