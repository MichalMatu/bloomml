#include "climate/application/ClimateCompositeInput.h"

namespace growbox::app::climate_io {

bool CompositeClimateSnapshotProvider::snapshot(std::uint64_t monotonic_ms,
                                                ClimateInputSnapshot& output) noexcept {
  output = {};

  // Refresh independent sensor sources even when the clock or schedule is
  // unavailable. Do not admit a control snapshot without a valid schedule.
  InsideEnvironmentSnapshot inside{};
  const bool inside_sampled = inside_source_.sample(monotonic_ms, inside);
  OutsideEnvironmentSnapshot outside{};
  const bool outside_sampled = outside_source_.sample(monotonic_ms, outside);

  ClimateWallClockSnapshot clock{};
  if (!clock_source_.sample(monotonic_ms, clock) || !clock.valid) {
    return false;
  }

  ClimateScheduleConfigSnapshot schedule_config{};
  if (!schedule_config_source_.resolve(monotonic_ms, clock, schedule_config)) {
    return false;
  }

  if (inside_sampled) {
    output.measurements.air_temperature_c = inside.air_temperature_c;
    output.measurements.relative_humidity_pct = inside.relative_humidity_pct;
    output.measurements.co2_ppm = inside.co2_ppm;
  }

  if (outside_sampled) {
    output.measurements.outside_temperature_c = outside.air_temperature_c;
    output.measurements.outside_humidity_pct = outside.relative_humidity_pct;
  }

  output.humidity_control_mode = schedule_config.humidity_control_mode;
  output.targets = schedule_config.targets;
  output.schedule = schedule_config.schedule;
  output.capabilities = schedule_config.capabilities;
  output.sensor_timeout_ms = schedule_config.sensor_timeout_ms;

  last_snapshot_ = output;
  last_clock_ = clock;
  last_snapshot_monotonic_ms_ = monotonic_ms;
  has_last_snapshot_ = true;
  return true;
}

} // namespace growbox::app::climate_io
