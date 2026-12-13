#pragma once

#include "../lab/IpoScenarioAdapters.h"
#include "climate/application/ClimateIoAdapters.h"
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/output/ConfiguredOutputPolicies.h"
#include <cassert>
#include <iostream>
#include <limits>

namespace bloomml::neutral_matrix {
using namespace bloomml::test_lab;

class NeverSend final : public output::OutputTransport {
public:
  output::TxResult send(const output::OutputCommand&) noexcept override {
    assert(false && "compilation must not issue transport requests");
    return {output::TransportStatus::NotAttempted, output::TransportError::Unavailable};
  }
};

class Snapshot final : public io::ClimateSnapshotProvider {
public:
  io::ClimateInputSnapshot frame{};
  bool snapshot(std::uint64_t, io::ClimateInputSnapshot& out) noexcept override {
    out = frame;
    return true;
  }
};

inline profile::NeutralClimateProfile makeProfile(unsigned mask, unsigned sensors, unsigned goals,
                                                  bool vpd) {
  profile::NeutralClimateProfile p{};
  p.temperature_enabled = (goals & 1U) != 0U;
  p.humidity_enabled = (goals & 2U) != 0U;
  p.schedule.humidity_mode =
      vpd ? climate::HumidityControlMode::Vpd : climate::HumidityControlMode::Rh;
  p.schedule.day.co2_enabled = (goals & 4U) != 0U;
  p.schedule.day.co2_ppm = p.schedule.day.co2_enabled ? 900.0F : 0.0F;
  auto& inv = p.inventory;
  if (sensors != 0U) {
    inv.devices[inv.device_count++] = {1U, ipo::Driver::Scd41, 0x62U, true};
    inv.signals[inv.signal_count++] = {ipo::SignalRole::InsideTemperature, 1U,
                                       ipo::Channel::Temperature, 0U};
  }
  if (sensors >= 2U)
    inv.signals[inv.signal_count++] = {ipo::SignalRole::InsideHumidity, 1U, ipo::Channel::Humidity,
                                       0U};
  if (sensors >= 3U) {
    inv.signals[inv.signal_count++] = {ipo::SignalRole::InsideCo2, 1U, ipo::Channel::Co2, 0U};
    inv.devices[inv.device_count++] = {2U, ipo::Driver::Xiaomi, 2U, true};
    inv.signals[inv.signal_count++] = {ipo::SignalRole::OutsideTemperature, 2U,
                                       ipo::Channel::Temperature, 0U};
    inv.signals[inv.signal_count++] = {ipo::SignalRole::OutsideHumidity, 2U, ipo::Channel::Humidity,
                                       0U};
  }
  for (unsigned role = 0; role < ipo::kMvpOutputRoleCount; ++role) {
    if (!(mask & (1U << role)))
      continue;
    const auto id = static_cast<std::uint16_t>(10U + role);
    inv.devices[inv.device_count++] = {id, ipo::Driver::GpioRelay, id, true};
    inv.actuators[inv.actuator_count++] = {static_cast<std::uint16_t>(100U + role),
                                           id,
                                           ipo::Channel::Switch,
                                           static_cast<ipo::OutputRole>(role),
                                           true,
                                           1200U,
                                           1300U};
  }
  return p;
}

inline void recordFrame(ipo::InputReadingRegistry& readings, unsigned sensors) {
  if (sensors != 0U) {
    assert(
        readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Temperature, 31.0, 100U, true));
    if (sensors >= 2U)
      assert(
          readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Humidity, 75.0, 200U, true));
    if (sensors >= 3U) {
      assert(readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Co2, 500.0, 300U, true));
      assert(
          readings.recordFor(ipo::Driver::Xiaomi, 2U, ipo::Channel::Temperature, 20.0, 400U, true));
      assert(readings.recordFor(ipo::Driver::Xiaomi, 2U, ipo::Channel::Humidity, 40.0, 500U, true));
    }
  }
}

inline void assertSafeSubset(const climate::ClimatePolicyRequest& safe,
                             const climate::ClimateCapabilities& caps) {
  assert(caps.heater || safe.heater == 0.0F);
  assert(caps.cooler || safe.cooler == 0.0F);
  assert(caps.exhaust_fan || safe.exhaust_fan == 0.0F);
  assert(caps.humidifier || safe.humidifier == 0.0F);
  assert(caps.dehumidifier || safe.dehumidifier == 0.0F);
  assert(caps.co2_doser || safe.co2_doser == 0.0F);
}

inline void run() {
  unsigned cases = 0U;
  for (unsigned mask = 0U; mask < 128U; ++mask) {
    NeverSend transport;
    output::ConfiguredOutputEquipment::Bindings bindings{};
    unsigned count = 0U;
    for (unsigned role = 0; role < ipo::kMvpOutputRoleCount; ++role) {
      if (!(mask & (1U << role)))
        continue;
      const auto id = static_cast<std::uint16_t>(10U + role);
      const auto endpoint = static_cast<std::uint16_t>(200U + role);
      bindings[count++] = {ipo::Driver::GpioRelay, id, endpoint, id, &transport};
    }
    for (unsigned sensors = 0; sensors < 4U; ++sensors) {
      for (unsigned goals = 0; goals < 8U; ++goals) {
        for (bool vpd : {false, true}) {
          const auto p = makeProfile(mask, sensors, goals, vpd);
          const auto compiled = profile::compileNeutralProfile(p);
          assert(compiled.valid() && compiled.output_plan.count == count);
          output::ConfiguredOutputEquipment equipment(compiled.profile.inventory, bindings, count);
          assert(equipment.valid());
          assert(equipment.policy().configured_empty == (count == 0U));
          assert(equipment.policy().count == count);
          if (count == 0U) {
            assert(equipment.status() == output::EquipmentStatus::Ok);
            assert(!equipment.route(1U) && !equipment.route(200U));
            assert(!equipment.capabilities().heater && !equipment.capabilities().exhaust_fan &&
                   !equipment.capabilities().cooler && !equipment.capabilities().humidifier &&
                   !equipment.capabilities().dehumidifier && !equipment.capabilities().co2_doser);
          }
          for (unsigned i = 0; i < count; ++i) {
            const auto* route = equipment.configured(bindings[i].endpoint);
            assert(route && route->physical_locator == bindings[i].locator);
            assert(route->min_on_ms == 1200U && route->min_off_ms == 1300U);
          }
          output::ConfiguredOutputPolicies policies(equipment);
          assert(policies.config().count == count);
          assert(policies.config().configured_empty == (count == 0U));
          ipo::InputReadingRegistry readings(compiled.profile.inventory);
          recordFrame(readings, sensors);
          Snapshot provider;
          profile::NeutralInputEvidence evidence{};
          assert(profile::projectNeutralInput(compiled, readings, 12U, equipment.capabilities(),
                                              provider.frame, evidence));
          assert(provider.frame.targets.temperature_enabled == bool(goals & 1U));
          assert(provider.frame.targets.humidity_enabled == bool(goals & 2U));
          assert(provider.frame.targets.co2_enabled == bool(goals & 4U));
          assert(provider.frame.humidity_control_mode == p.schedule.humidity_mode);
          assert(provider.frame.schedule.light_level == ((mask & 4U) ? 1.0F : 0.0F));
          assert(provider.frame.measurements.air_temperature_c.valid == (sensors != 0U));
          assert(provider.frame.measurements.relative_humidity_pct.valid == (sensors >= 2U));
          assert(provider.frame.measurements.co2_ppm.valid == (sensors >= 3U));
          assert(provider.frame.measurements.outside_temperature_c.valid == (sensors >= 3U));
          if (sensors != 0U) {
            assert(evidence.inside_temperature.device_id == 1U);
            assert(evidence.inside_temperature.age_ms == 100U);
          }
          io::ClimateInputAdapter adapter(provider);
          climate::ClimateControllerInput input{};
          assert(adapter.sample(1000U, input));
          climate::ClimateRuntimeController controller{};
          climate::ClimateRuntimeDecision decision{};
          assert(controller.step(input, 1000U, decision) == climate::ClimateRuntimeStatus::Ok);
          assert(!decision.authoritative_ml && !decision.ml_evaluated);
          assert(decision.rule_goals.disabled == (7U ^ goals));
          assertSafeSubset(decision.rule.safe, input.capabilities);
          if (sensors == 0U)
            assert(decision.rule_goals.measurement_unusable == goals);
          if (sensors < 2U) {
            const auto active = [](const climate::ClimatePolicyRequest& r) {
              return r.heater > 0.0F || r.cooler > 0.0F || r.exhaust_fan > 0.0F ||
                     r.humidifier > 0.0F || r.dehumidifier > 0.0F || r.co2_doser > 0.0F;
            };
            // Safety always returns OFF. Intervention evidence is emitted
            // only when a nonzero arbitrated request was actually blocked.
            assert(!active(decision.rule.safe));
            assert(bool(decision.rule.safety_interventions & climate::RequiredSensorUnusable) ==
                   active(decision.rule.arbitrated));
          }
          if (sensors < 3U)
            assert(decision.rule.safe.co2_doser == 0.0F);
          ++cases;
        }
      }
    }
  }
  assert(cases == 8192U);
  std::cout << "C2 neutral subset matrix: " << cases << " cases PASS\n";

  // Preserve stale, invalid, unavailable and ambiguous selection diagnostics.
  auto p = makeProfile(1U, 3U, 7U, false);
  const auto compiled = profile::compileNeutralProfile(p);
  assert(compiled.valid());
  ipo::InputReadingRegistry readings(compiled.profile.inventory);
  assert(
      readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Temperature, 30.0, 31000U, true));
  assert(readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Humidity,
                            std::numeric_limits<double>::quiet_NaN(), 10U, true));
  io::ClimateInputSnapshot snapshot{};
  profile::NeutralInputEvidence evidence{};
  assert(profile::projectNeutralInput(compiled, readings, 12U, {}, snapshot, evidence));
  assert(!snapshot.measurements.air_temperature_c.valid &&
         evidence.inside_temperature.stale_sources == 1U);
  assert(!snapshot.measurements.relative_humidity_pct.valid &&
         evidence.inside_humidity.invalid_sources == 1U);
  assert(!snapshot.measurements.co2_ppm.valid && evidence.inside_co2.unavailable_sources == 1U);
  assert(!readings.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Temperature, 25.0, 0U, true));
  assert(profile::projectNeutralInput(compiled, readings, 12U, {}, snapshot, evidence));
  assert(evidence.inside_temperature.status == ipo::SignalSelectionStatus::AmbiguousReading);
  assert(!snapshot.measurements.air_temperature_c.valid);
  ipo::InputReadingRegistry unrelated(p.inventory);
  assert(!profile::projectNeutralInput(compiled, unrelated, 12U, {}, snapshot, evidence));
}
} // namespace bloomml::neutral_matrix
