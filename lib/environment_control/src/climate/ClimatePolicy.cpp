#include "ClimatePolicy.h"

#include "ClimateMath.h"

#include <algorithm>
#include <cmath>

namespace growbox::climate::policy {
namespace {

constexpr float kTemperatureDeadbandC = 0.3F;
constexpr float kHumidityDeadbandPct = 2.0F;
constexpr float kVpdDeadbandKpa = 0.08F;
constexpr float kCo2DeadbandPpm = 50.0F;
constexpr float kTemperatureFullScaleC = 4.0F;
constexpr float kHumidityFullScalePct = 18.0F;
constexpr float kVpdFullScaleKpa = 0.7F;
constexpr float kCo2FullScalePpm = 500.0F;
constexpr float kAbsoluteHumidityBenefitDeadbandGm3 = 0.5F;
constexpr float kAbsoluteHumidityBenefitFullScaleGm3 = 3.0F;
constexpr float kMinimumTemperatureC = 8.0F;
constexpr float kMaximumTemperatureC = 42.0F;
constexpr float kMaximumHumidityPct = 95.0F;
constexpr float kMaximumCo2Ppm = 1800.0F;

float clip01(float value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0F;
  }
  return std::clamp(value, 0.0F, 1.0F);
}

bool usable(const MeasuredValue& value, std::uint64_t timeout_ms) noexcept {
  return value.valid && value.age_ms <= timeout_ms && std::isfinite(value.value);
}

float level(float error, float deadband, float full_scale) noexcept {
  const float excess = std::max(0.0F, std::abs(error) - deadband);
  return clip01(excess / std::max(1.0e-9F, full_scale));
}

float absoluteHumidityGm3(float temperature_c, float relative_humidity_pct) noexcept {
  const float humidity = std::clamp(relative_humidity_pct, 0.0F, 100.0F);
  const float vapor_pressure_hpa =
      saturationVapourPressureKpa(temperature_c) * 10.0F * humidity / 100.0F;
  return 216.7F * vapor_pressure_hpa / (temperature_c + 273.15F);
}

bool anyActive(const ClimatePolicyRequest& request) noexcept {
  return request.heater > 0.0F || request.cooler > 0.0F || request.exhaust_fan > 0.0F ||
         request.humidifier > 0.0F || request.dehumidifier > 0.0F || request.co2_doser > 0.0F;
}

ClimatePolicyRequest clippedImpl(const ClimatePolicyRequest& request) noexcept {
  ClimatePolicyRequest result{};
  result.heater = clip01(request.heater);
  result.cooler = clip01(request.cooler);
  result.exhaust_fan = clip01(request.exhaust_fan);
  result.humidifier = clip01(request.humidifier);
  result.dehumidifier = clip01(request.dehumidifier);
  result.co2_doser = clip01(request.co2_doser);
  return result;
}

ClimatePolicyRequest ruleRequestImpl(const ClimateControllerInput& input) noexcept {
  ClimatePolicyRequest request{};
  const auto& measurements = input.state.measurements;
  const bool temp_ok = usable(measurements.air_temperature_c, input.sensor_timeout_ms);
  const bool humidity_ok = usable(measurements.relative_humidity_pct, input.sensor_timeout_ms);
  // Preserve the legacy paired-goal behavior. Explicit partial goals can produce
  // diagnostic intent; the unchanged independent safety stage still gates it.
  if (input.targets.temperature_enabled && input.targets.humidity_enabled &&
      (!temp_ok || !humidity_ok)) {
    return request;
  }

  const float temperature = measurements.air_temperature_c.value;
  const float humidity = measurements.relative_humidity_pct.value;
  const bool temperature_goal = temp_ok && input.targets.temperature_enabled &&
                                std::isfinite(input.targets.air_temperature_c);
  const float temperature_error =
      temperature_goal ? temperature - input.targets.air_temperature_c : 0.0F;
  const float temperature_level =
      level(temperature_error, kTemperatureDeadbandC, kTemperatureFullScaleC);
  if (temperature_error < -kTemperatureDeadbandC && input.capabilities.heater) {
    request.heater = temperature_level;
  } else if (temperature_error > kTemperatureDeadbandC && input.capabilities.cooler) {
    request.cooler = temperature_level;
  }

  float humidity_error = humidity - input.targets.relative_humidity_pct;
  float humidity_deadband = kHumidityDeadbandPct;
  float humidity_full_scale = kHumidityFullScalePct;
  bool too_dry = humidity_error < -humidity_deadband;
  bool too_humid = humidity_error > humidity_deadband;
  if (input.humidity_control_mode == HumidityControlMode::Vpd) {
    humidity_error = airVpdKpa(temperature, humidity) - input.targets.air_vpd_kpa;
    humidity_deadband = kVpdDeadbandKpa;
    humidity_full_scale = kVpdFullScaleKpa;
    too_dry = humidity_error > humidity_deadband;
    too_humid = humidity_error < -humidity_deadband;
  }
  if (!input.targets.humidity_enabled || !humidity_ok ||
      (input.humidity_control_mode == HumidityControlMode::Vpd && !temp_ok) ||
      !std::isfinite(humidity_error)) {
    too_dry = false;
    too_humid = false;
  }
  const float humidity_level = level(humidity_error, humidity_deadband, humidity_full_scale);
  if (too_dry && input.capabilities.humidifier) {
    request.humidifier = humidity_level;
  } else if (too_humid && input.capabilities.dehumidifier) {
    request.dehumidifier = humidity_level;
  }

  const bool outside_temperature_ok =
      usable(measurements.outside_temperature_c, input.sensor_timeout_ms);
  const bool outside_humidity_ok =
      usable(measurements.outside_humidity_pct, input.sensor_timeout_ms);
  if (input.capabilities.exhaust_fan) {
    // This is a directional opportunity score, not a prediction of air
    // exchange, chamber temperature, actuator power or response time.
    float thermal_direction = 0.0F;
    if (temp_ok && outside_temperature_ok) {
      thermal_direction = measurements.outside_temperature_c.value - temperature;
      const bool thermal_benefit =
          (temperature_error > kTemperatureDeadbandC && thermal_direction < 0.0F) ||
          (temperature_error < -kTemperatureDeadbandC && thermal_direction > 0.0F);
      if (thermal_benefit) {
        request.exhaust_fan =
            level(std::min(std::abs(temperature_error), std::abs(thermal_direction)),
                  kTemperatureDeadbandC, kTemperatureFullScaleC);
      }
    }

    // Moisture transport is assessed using absolute humidity;
    // RH alone is not evidence of wetter/drier intake. Temperature effects
    // remain a separate directional constraint, not a forecast.
    const bool worsens_temperature =
        (temperature_error > kTemperatureDeadbandC && thermal_direction > 0.0F) ||
        (temperature_error < -kTemperatureDeadbandC && thermal_direction < 0.0F);
    if ((too_humid || too_dry) && temp_ok && humidity_ok && outside_temperature_ok &&
        outside_humidity_ok && !worsens_temperature) {
      const float inside_absolute_humidity = absoluteHumidityGm3(temperature, humidity);
      const float intake_absolute_humidity = absoluteHumidityGm3(
          measurements.outside_temperature_c.value, measurements.outside_humidity_pct.value);
      const float moisture_gap = too_humid ? inside_absolute_humidity - intake_absolute_humidity
                                           : intake_absolute_humidity - inside_absolute_humidity;
      if (moisture_gap > kAbsoluteHumidityBenefitDeadbandGm3) {
        const float benefit = level(moisture_gap, kAbsoluteHumidityBenefitDeadbandGm3,
                                    kAbsoluteHumidityBenefitFullScaleGm3);
        request.exhaust_fan = std::max(request.exhaust_fan, std::min(humidity_level, benefit));
      }
    }
  }

  // A scheduled lamp is not proof of emitted heat. Only a fresh measured
  // rising temperature trend near the upper target band permits anticipatory
  // cooling. The normalized demand is a heuristic, not watts or a forecast.
  const auto& trend = input.state.trends.temperature;
  if (temperature_goal && std::isfinite(input.schedule.light_level) &&
      input.schedule.light_level > 0.0F && trend.available && std::isfinite(trend.rate_per_min) &&
      temperature_error >= 0.0F && temperature_error <= kTemperatureDeadbandC) {
    constexpr float kRisingTrendDeadbandCPerMin = 0.1F;
    constexpr float kRisingTrendFullScaleCPerMin = 1.0F;
    if (trend.rate_per_min > kRisingTrendDeadbandCPerMin) {
      const float anticipatory =
          level(trend.rate_per_min, kRisingTrendDeadbandCPerMin, kRisingTrendFullScaleCPerMin);
      if (input.capabilities.cooler) {
        request.cooler = std::max(request.cooler, anticipatory);
      } else if (input.capabilities.exhaust_fan && outside_temperature_ok &&
                 measurements.outside_temperature_c.value < temperature - kTemperatureDeadbandC) {
        request.exhaust_fan = std::max(request.exhaust_fan, anticipatory);
      }
    }
  }

  if (input.targets.co2_enabled && std::isfinite(input.targets.co2_ppm) &&
      input.targets.co2_ppm > 0.0F && usable(measurements.co2_ppm, input.sensor_timeout_ms)) {
    const float co2_error = input.targets.co2_ppm - measurements.co2_ppm.value;
    if (co2_error > kCo2DeadbandPpm && input.capabilities.co2_doser) {
      request.co2_doser = level(co2_error, kCo2DeadbandPpm, kCo2FullScalePpm);
    } else if (co2_error < -kCo2DeadbandPpm && input.capabilities.exhaust_fan &&
               measurements.co2_ppm.value < kMaximumCo2Ppm) {
      // A ventilation request is a conditional means of dilution, not a
      // prediction of outdoor CO2 or proof of physical concentration change.
      // At the emergency threshold the independent safety stage owns the override.
      request.exhaust_fan =
          std::max(request.exhaust_fan, level(co2_error, kCo2DeadbandPpm, kCo2FullScalePpm));
    }
  }
  // Ventilation requested for temperature, moisture or CO2 takes precedence
  // over enrichment. Never deliberately enrich while requesting exhaust.
  // Thermal and moisture compensators may coexist when needed; opposing
  // direct actuators remain handled by the existing shared arbitration.
  if (request.exhaust_fan > 0.0F)
    request.co2_doser = 0.0F;
  return clippedImpl(request);
}

ClimatePolicyRequest arbitrate(const ClimatePolicyRequest& raw,
                               const ClimateCapabilities& capabilities,
                               std::uint32_t& interventions) noexcept {
  ClimatePolicyRequest result = clippedImpl(raw);
  interventions = InterventionNone;
  const auto maskUnavailable = [&](float& value, bool available, std::uint32_t reason) {
    if (!available && value > 0.0F) {
      value = 0.0F;
      interventions |= reason;
    }
  };
  maskUnavailable(result.heater, capabilities.heater, UnavailableHeater);
  maskUnavailable(result.cooler, capabilities.cooler, UnavailableCooler);
  maskUnavailable(result.exhaust_fan, capabilities.exhaust_fan, UnavailableExhaustFan);
  maskUnavailable(result.humidifier, capabilities.humidifier, UnavailableHumidifier);
  maskUnavailable(result.dehumidifier, capabilities.dehumidifier, UnavailableDehumidifier);
  maskUnavailable(result.co2_doser, capabilities.co2_doser, UnavailableCo2Doser);
  if (result.heater > 0.0F && result.cooler > 0.0F) {
    if (result.heater >= result.cooler) {
      result.cooler = 0.0F;
    } else {
      result.heater = 0.0F;
    }
    interventions |= OppositionHeaterCooler;
  }
  if (result.humidifier > 0.0F && result.dehumidifier > 0.0F) {
    if (result.humidifier >= result.dehumidifier) {
      result.dehumidifier = 0.0F;
    } else {
      result.humidifier = 0.0F;
    }
    interventions |= OppositionHumidifierDehumidifier;
  }
  return result;
}

ClimatePolicyRequest safety(const ClimatePolicyRequest& arbitrated,
                            const ClimateControllerInput& input,
                            std::uint32_t& interventions) noexcept {
  ClimatePolicyRequest result = clippedImpl(arbitrated);
  interventions = InterventionNone;
  const auto& measurements = input.state.measurements;
  const bool temperature_ok = usable(measurements.air_temperature_c, input.sensor_timeout_ms);
  const bool humidity_ok = usable(measurements.relative_humidity_pct, input.sensor_timeout_ms);
  if (!temperature_ok || !humidity_ok) {
    if (anyActive(result)) {
      interventions |= RequiredSensorUnusable;
    }
    return {};
  }

  const bool co2_ok = usable(measurements.co2_ppm, input.sensor_timeout_ms);
  if ((!input.targets.co2_enabled || !co2_ok) && result.co2_doser > 0.0F) {
    result.co2_doser = 0.0F;
    interventions |= Co2DosingInhibited;
  }

  const float temperature = measurements.air_temperature_c.value;
  if (temperature >= kMaximumTemperatureC) {
    if (result.heater > 0.0F || result.humidifier > 0.0F || result.co2_doser > 0.0F) {
      interventions |= HighTemperature;
    }
    result.heater = 0.0F;
    result.humidifier = 0.0F;
    result.co2_doser = 0.0F;
    result.cooler = input.capabilities.cooler ? 1.0F : 0.0F;
    result.exhaust_fan = input.capabilities.exhaust_fan ? 1.0F : 0.0F;
  } else if (temperature <= kMinimumTemperatureC) {
    if (result.cooler > 0.0F || result.exhaust_fan > 0.0F) {
      interventions |= LowTemperature;
    }
    result.cooler = 0.0F;
    result.exhaust_fan = 0.0F;
    result.heater = input.capabilities.heater ? 1.0F : 0.0F;
  }

  if (measurements.relative_humidity_pct.value >= kMaximumHumidityPct) {
    if (result.humidifier > 0.0F) {
      interventions |= HighHumidity;
    }
    result.humidifier = 0.0F;
    result.dehumidifier = input.capabilities.dehumidifier ? 1.0F : 0.0F;
    result.co2_doser = 0.0F;
  }

  if (co2_ok && measurements.co2_ppm.value >= kMaximumCo2Ppm) {
    if (result.co2_doser > 0.0F) {
      interventions |= HighCo2;
    }
    result.co2_doser = 0.0F;
    if (input.capabilities.exhaust_fan) {
      result.exhaust_fan = 1.0F;
    }
  }
  return clippedImpl(result);
}

void evaluateImpl(const ClimatePolicyRequest& raw, const ClimateControllerInput& input,
                  ClimatePolicyEvaluation& evaluation) noexcept {
  evaluation.raw = clippedImpl(raw);
  evaluation.arbitrated =
      arbitrate(evaluation.raw, input.capabilities, evaluation.arbitration_interventions);
  evaluation.safe = safety(evaluation.arbitrated, input, evaluation.safety_interventions);
}

bool finiteRequestImpl(const ClimatePolicyRequest& request) noexcept {
  return std::isfinite(request.heater) && std::isfinite(request.cooler) &&
         std::isfinite(request.exhaust_fan) && std::isfinite(request.humidifier) &&
         std::isfinite(request.dehumidifier) && std::isfinite(request.co2_doser);
}

ClimatePolicyRequest applyDeadzoneImpl(const ClimatePolicyRequest& raw, float threshold) noexcept {
  ClimatePolicyRequest result = clippedImpl(raw);
  const float deadzone = std::clamp(std::isfinite(threshold) ? threshold : 0.05F, 0.0F, 0.999F);
  const auto zeroSmall = [deadzone](float& value) {
    if (value <= deadzone) {
      value = 0.0F;
    }
  };
  zeroSmall(result.heater);
  zeroSmall(result.cooler);
  zeroSmall(result.exhaust_fan);
  zeroSmall(result.humidifier);
  zeroSmall(result.dehumidifier);
  zeroSmall(result.co2_doser);
  return result;
}

} // namespace

ClimatePolicyRequest ruleRequest(const ClimateControllerInput& input) noexcept {
  return ruleRequestImpl(input);
}
void evaluate(const ClimatePolicyRequest& raw, const ClimateControllerInput& input,
              ClimatePolicyEvaluation& evaluation) noexcept {
  evaluateImpl(raw, input, evaluation);
}
ClimateGoalDiagnostics diagnoseGoals(const ClimateControllerInput& input,
                                     const ClimatePolicyEvaluation& rule) noexcept {
  ClimateGoalDiagnostics d{};
  const auto& m = input.state.measurements;
  const auto& c = input.capabilities;
  const auto& t = input.targets;
  const bool temp_ok = usable(m.air_temperature_c, input.sensor_timeout_ms);
  const bool humidity_ok = usable(m.relative_humidity_pct, input.sensor_timeout_ms);
  const bool outside_t = usable(m.outside_temperature_c, input.sensor_timeout_ms);
  const bool outside_h = usable(m.outside_humidity_pct, input.sensor_timeout_ms);
  const bool co2_ok = usable(m.co2_ppm, input.sensor_timeout_ms);
  // Report an unmet goal even if another goal prevents action.
  const auto assess = [&](std::uint8_t goal, bool equipment, bool direct_raw, bool direct_safe,
                          bool ventilation_route) {
    d.unmet |= goal;
    if (!equipment)
      d.no_equipment |= goal;
    const bool fan_raw = ventilation_route && rule.raw.exhaust_fan > 0.0F;
    const bool fan_safe = ventilation_route && rule.safe.exhaust_fan > 0.0F;
    if (fan_safe)
      d.conditional_ventilation |= goal;
    if (!direct_safe && !fan_safe) {
      d.no_usable_route |= goal;
      if (equipment && (direct_raw || fan_raw || !temp_ok || !humidity_ok))
        d.constrained |= goal;
    }
  };
  const float temperature = m.air_temperature_c.value;
  const float humidity = m.relative_humidity_pct.value;
  const float temperature_error = temperature - t.air_temperature_c;
  const float thermal_direction = m.outside_temperature_c.value - temperature;
  const bool thermal_conflict =
      t.temperature_enabled && temp_ok &&
      ((temperature_error > kTemperatureDeadbandC && thermal_direction > 0.0F) ||
       (temperature_error < -kTemperatureDeadbandC && thermal_direction < 0.0F));
  if (!t.temperature_enabled)
    d.disabled |= GoalTemperature;
  else if (!std::isfinite(t.air_temperature_c))
    d.target_invalid |= GoalTemperature;
  else if (!temp_ok)
    d.measurement_unusable |= GoalTemperature;
  else if (std::abs(temperature_error) > kTemperatureDeadbandC) {
    const bool cold = temperature_error < 0.0F;
    if (c.exhaust_fan && !outside_t)
      d.ventilation_uncertain |= GoalTemperature;
    const bool vent = c.exhaust_fan && outside_t &&
                      (cold ? thermal_direction > kTemperatureDeadbandC
                            : thermal_direction < -kTemperatureDeadbandC);
    assess(GoalTemperature, (cold ? c.heater : c.cooler) || c.exhaust_fan,
           (cold ? rule.raw.heater : rule.raw.cooler) > 0.0F,
           (cold ? rule.safe.heater : rule.safe.cooler) > 0.0F, vent);
  }
  const bool vpd = input.humidity_control_mode == HumidityControlMode::Vpd;
  const float humidity_target = vpd ? t.air_vpd_kpa : t.relative_humidity_pct;
  if (!t.humidity_enabled)
    d.disabled |= GoalHumidity;
  else if (!std::isfinite(humidity_target))
    d.target_invalid |= GoalHumidity;
  else if (!humidity_ok || (vpd && !temp_ok))
    d.measurement_unusable |= GoalHumidity;
  else {
    const float error =
        vpd ? airVpdKpa(temperature, humidity) - humidity_target : humidity - humidity_target;
    const float deadband = vpd ? kVpdDeadbandKpa : kHumidityDeadbandPct;
    if (std::abs(error) > deadband) {
      const bool dry = vpd ? error > 0.0F : error < 0.0F;
      bool vent = false;
      if (c.exhaust_fan && (!temp_ok || !outside_t || !outside_h))
        d.ventilation_uncertain |= GoalHumidity;
      if (c.exhaust_fan && temp_ok && outside_t && outside_h && thermal_conflict)
        d.constrained |= GoalHumidity;
      if (c.exhaust_fan && temp_ok && outside_t && outside_h && !thermal_conflict) {
        const float gap =
            absoluteHumidityGm3(m.outside_temperature_c.value, m.outside_humidity_pct.value) -
            absoluteHumidityGm3(temperature, humidity);
        vent = (dry ? gap : -gap) > kAbsoluteHumidityBenefitDeadbandGm3;
      }
      assess(GoalHumidity, (dry ? c.humidifier : c.dehumidifier) || c.exhaust_fan,
             (dry ? rule.raw.humidifier : rule.raw.dehumidifier) > 0.0F,
             (dry ? rule.safe.humidifier : rule.safe.dehumidifier) > 0.0F, vent);
    }
  }
  if (!t.co2_enabled)
    d.disabled |= GoalCo2;
  else {
    if (!std::isfinite(t.co2_ppm) || t.co2_ppm <= 0.0F)
      d.target_invalid |= GoalCo2;
    else if (!co2_ok)
      d.measurement_unusable |= GoalCo2;
    else {
      const float error = t.co2_ppm - m.co2_ppm.value;
      if (error > kCo2DeadbandPpm) {
        assess(GoalCo2, c.co2_doser, rule.raw.co2_doser > 0.0F, rule.safe.co2_doser > 0.0F, false);
        if (c.co2_doser && rule.raw.exhaust_fan > 0.0F)
          d.constrained |= GoalCo2;
      } else if (error < -kCo2DeadbandPpm) {
        // No measured outside CO2, so dilution is only conditional.
        if (c.exhaust_fan)
          d.ventilation_uncertain |= GoalCo2;
        assess(GoalCo2, c.exhaust_fan, false, false, c.exhaust_fan);
      }
    }
  }
  return d;
}
bool finiteRequest(const ClimatePolicyRequest& request) noexcept {
  return finiteRequestImpl(request);
}
ClimatePolicyRequest applyDeadzone(const ClimatePolicyRequest& raw, float threshold) noexcept {
  return applyDeadzoneImpl(raw, threshold);
}
ClimatePolicyRequest clipped(const ClimatePolicyRequest& request) noexcept {
  return clippedImpl(request);
}

} // namespace growbox::climate::policy
