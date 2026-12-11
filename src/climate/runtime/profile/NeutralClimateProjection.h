#pragma once

#include "IpoInputReadingRegistry.h"
#include "climate/application/ClimateSnapshotContract.h"
#include "climate/runtime/profile/NeutralClimateProfile.h"

namespace growbox::app::climate_io::runtime::profile {

// Preserve selector evidence separately from controller measurement values.
// Neither a configured role nor a selected reading implies physical admission.
struct NeutralInputEvidence {
  ::growbox::ipo::SignalSelection inside_temperature{};
  ::growbox::ipo::SignalSelection inside_humidity{};
  ::growbox::ipo::SignalSelection inside_co2{};
  ::growbox::ipo::SignalSelection outside_temperature{};
  ::growbox::ipo::SignalSelection outside_humidity{};
};

inline bool projectNeutralInput(const NeutralCompilation& compiled,
                                const ::growbox::ipo::InputReadingRegistry& readings,
                                std::uint8_t hour,
                                const ::growbox::climate::ClimateCapabilities& available,
                                ClimateInputSnapshot& output,
                                NeutralInputEvidence& evidence) noexcept {
  using namespace ::growbox::ipo;
  output = {};
  evidence = {};
  if (&readings.inventory() != &compiled.profile.inventory)
    return false;
  ClimateScheduleConfigSnapshot schedule{};
  if (!projectNeutralSchedule(compiled, hour, available, schedule))
    return false;
  const auto select = [&](SignalRole role, SignalSelection& selected) {
    selected = readings.select(role, schedule.sensor_timeout_ms);
    if (!selected.usable())
      return ::growbox::climate::MeasuredValue{};
    return ::growbox::climate::MeasuredValue{static_cast<float>(selected.value), true,
                                             selected.age_ms};
  };
  output.measurements.air_temperature_c =
      select(SignalRole::InsideTemperature, evidence.inside_temperature);
  output.measurements.relative_humidity_pct =
      select(SignalRole::InsideHumidity, evidence.inside_humidity);
  output.measurements.co2_ppm = select(SignalRole::InsideCo2, evidence.inside_co2);
  output.measurements.outside_temperature_c =
      select(SignalRole::OutsideTemperature, evidence.outside_temperature);
  output.measurements.outside_humidity_pct =
      select(SignalRole::OutsideHumidity, evidence.outside_humidity);
  output.humidity_control_mode = schedule.humidity_control_mode;
  output.targets = schedule.targets;
  output.schedule = schedule.schedule;
  output.capabilities = schedule.capabilities;
  output.sensor_timeout_ms = schedule.sensor_timeout_ms;
  return true;
}
} // namespace growbox::app::climate_io::runtime::profile
