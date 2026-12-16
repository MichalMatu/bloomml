#pragma once

#include "climate/runtime/admin/CycleSnapshotMailbox.h"
#include "climate/runtime/admin/StatusJsonWriter.h"

namespace growbox::app::climate_io::runtime::admin {

namespace climate = ::growbox::climate;

inline const char* measurementName(climate::MeasurementStatus value) noexcept {
  switch (value) {
  case climate::MeasurementStatus::Unavailable:
    return "unavailable";
  case climate::MeasurementStatus::Invalid:
    return "invalid";
  case climate::MeasurementStatus::Stale:
    return "stale";
  case climate::MeasurementStatus::Fresh:
    return "fresh";
  }
  return nullptr;
}

inline const char* humidityName(climate::HumidityControlMode value) noexcept {
  switch (value) {
  case climate::HumidityControlMode::Rh:
    return "rh";
  case climate::HumidityControlMode::Vpd:
    return "vpd";
  }
  return nullptr;
}

inline const char* policyName(climate::ClimatePolicyMode value) noexcept {
  switch (value) {
  case climate::ClimatePolicyMode::Rule:
    return "rule";
  case climate::ClimatePolicyMode::MlShadow:
    return "ml_shadow";
  case climate::ClimatePolicyMode::MlActive:
    return "ml_active";
  }
  return nullptr;
}

inline const char* runtimeName(climate::ClimateRuntimeStatus value) noexcept {
  switch (value) {
  case climate::ClimateRuntimeStatus::Ok:
    return "ok";
  case climate::ClimateRuntimeStatus::MlProviderMissing:
    return "ml_provider_missing";
  case climate::ClimateRuntimeStatus::MlInferenceFailed:
    return "ml_inference_failed";
  case climate::ClimateRuntimeStatus::MlActiveNotAllowed:
    return "ml_active_not_allowed";
  case climate::ClimateRuntimeStatus::MlUnsupportedGoals:
    return "ml_unsupported_goals";
  }
  return nullptr;
}

inline const char* loopName(climate::ClimateLoopIoStatus value) noexcept {
  switch (value) {
  case climate::ClimateLoopIoStatus::Ok:
    return "ok";
  case climate::ClimateLoopIoStatus::InputUnavailable:
    return "input_unavailable";
  case climate::ClimateLoopIoStatus::ActuatorApplyFailed:
    return "actuator_apply_failed";
  case climate::ClimateLoopIoStatus::ActuatorFaultLatched:
    return "actuator_fault_latched";
  case climate::ClimateLoopIoStatus::PartialExecution:
    return "partial_execution";
  }
  return nullptr;
}

// The measurement age/status refers to the captured input, not a new sample.
inline void writeMeasurement(StatusJsonWriter& w, const climate::MeasuredValue& value,
                             std::uint64_t timeout_ms) noexcept {
  const auto view = projectMeasurement(value, timeout_ms);
  if (!view) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("status");
  w.token(measurementName(view->status));
  w.raw(",");
  w.key("value");
  view->value ? w.number(*view->value) : w.null();
  w.raw(",");
  w.key("age_ms");
  view->age_ms ? w.integer(*view->age_ms) : w.null();
  w.raw("}");
}

template <typename Levels>
inline void writeLevels(StatusJsonWriter& w, const Levels& levels) noexcept {
  w.raw("{");
  w.key("heater");
  w.level(levels.heater);
  w.raw(",");
  w.key("cooler");
  w.level(levels.cooler);
  w.raw(",");
  w.key("exhaust_fan");
  w.level(levels.exhaust_fan);
  w.raw(",");
  w.key("humidifier");
  w.level(levels.humidifier);
  w.raw(",");
  w.key("dehumidifier");
  w.level(levels.dehumidifier);
  w.raw(",");
  w.key("co2_doser");
  w.level(levels.co2_doser);
  w.raw("}");
}

inline void writeExecution(StatusJsonWriter& w,
                           const climate::ClimateExecutionProjection& execution) noexcept {
  if ((execution.known_mask & ~climate::ClimateExecutionKnownAll) != 0U) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("heater");
  execution.known(climate::ClimateExecutionKnownHeater) ? w.level(execution.executed.heater)
                                                        : w.null();
  w.raw(",");
  w.key("cooler");
  execution.known(climate::ClimateExecutionKnownCooler) ? w.level(execution.executed.cooler)
                                                        : w.null();
  w.raw(",");
  w.key("exhaust_fan");
  execution.known(climate::ClimateExecutionKnownExhaustFan)
      ? w.level(execution.executed.exhaust_fan)
      : w.null();
  w.raw(",");
  w.key("humidifier");
  execution.known(climate::ClimateExecutionKnownHumidifier) ? w.level(execution.executed.humidifier)
                                                            : w.null();
  w.raw(",");
  w.key("dehumidifier");
  execution.known(climate::ClimateExecutionKnownDehumidifier)
      ? w.level(execution.executed.dehumidifier)
      : w.null();
  w.raw(",");
  w.key("co2_doser");
  execution.known(climate::ClimateExecutionKnownCo2Doser) ? w.level(execution.executed.co2_doser)
                                                          : w.null();
  w.raw("}");
}

inline void writeCapabilities(StatusJsonWriter& w,
                              const climate::ClimateCapabilities& caps) noexcept {
  w.raw("{");
  w.key("heater");
  w.boolean(caps.heater);
  w.raw(",");
  w.key("cooler");
  w.boolean(caps.cooler);
  w.raw(",");
  w.key("exhaust_fan");
  w.boolean(caps.exhaust_fan);
  w.raw(",");
  w.key("humidifier");
  w.boolean(caps.humidifier);
  w.raw(",");
  w.key("dehumidifier");
  w.boolean(caps.dehumidifier);
  w.raw(",");
  w.key("co2_doser");
  w.boolean(caps.co2_doser);
  w.raw("}");
}

inline void writeTargets(StatusJsonWriter& w, const climate::ClimateTargets& targets) noexcept {
  w.raw("{");
  w.key("air_temperature_c");
  w.number(targets.air_temperature_c);
  w.raw(",");
  w.key("relative_humidity_pct");
  w.number(targets.relative_humidity_pct);
  w.raw(",");
  w.key("air_vpd_kpa");
  w.number(targets.air_vpd_kpa);
  w.raw(",");
  w.key("co2_enabled");
  w.boolean(targets.co2_enabled);
  w.raw(",");
  w.key("co2_ppm");
  w.number(targets.co2_ppm);
  // Absence preserves legacy enabled semantics. Explicitly expose nonlegacy goals.
  if (!targets.temperature_enabled || !targets.humidity_enabled) {
    w.raw(",");
    w.key("temperature_enabled");
    w.boolean(targets.temperature_enabled);
    w.raw(",");
    w.key("humidity_enabled");
    w.boolean(targets.humidity_enabled);
  }
  w.raw("}");
}

inline void writeMeasurements(StatusJsonWriter& w, const climate::ClimateMeasurements& measurements,
                              std::uint64_t timeout_ms) noexcept {
  w.raw("{");
  w.key("air_temperature_c");
  writeMeasurement(w, measurements.air_temperature_c, timeout_ms);
  w.raw(",");
  w.key("relative_humidity_pct");
  writeMeasurement(w, measurements.relative_humidity_pct, timeout_ms);
  w.raw(",");
  w.key("co2_ppm");
  writeMeasurement(w, measurements.co2_ppm, timeout_ms);
  w.raw(",");
  w.key("outside_temperature_c");
  writeMeasurement(w, measurements.outside_temperature_c, timeout_ms);
  w.raw(",");
  w.key("outside_humidity_pct");
  writeMeasurement(w, measurements.outside_humidity_pct, timeout_ms);
  w.raw("}");
}

inline void writeControlInput(StatusJsonWriter& w,
                              const climate::ClimateControllerInput& input) noexcept {
  if (input.sensor_timeout_ms == 0U) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("sensor_timeout_ms");
  w.integer(input.sensor_timeout_ms);
  w.raw(",");
  w.key("measurements");
  writeMeasurements(w, input.state.measurements, input.sensor_timeout_ms);
  w.raw(",");
  w.key("humidity_mode");
  w.token(humidityName(input.humidity_control_mode));
  w.raw(",");
  w.key("targets");
  writeTargets(w, input.targets);
  w.raw(",");
  w.key("light_level");
  w.level(input.schedule.light_level);
  w.raw(",");
  w.key("capabilities");
  writeCapabilities(w, input.capabilities);
  w.raw(",");
  w.key("previous");
  writeLevels(w, input.previous);
  w.raw("}");
}

inline void writeGoalDiagnostics(StatusJsonWriter& w,
                                 const climate::ClimateGoalDiagnostics& goals) noexcept {
  constexpr std::uint8_t known =
      climate::GoalTemperature | climate::GoalHumidity | climate::GoalCo2;
  if ((goals.unmet | goals.measurement_unusable | goals.target_invalid | goals.no_equipment |
       goals.no_usable_route | goals.constrained | goals.conditional_ventilation | goals.disabled |
       goals.ventilation_uncertain) &
      ~known) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("unmet");
  w.integer(goals.unmet);
  w.raw(",");
  w.key("measurement_unusable");
  w.integer(goals.measurement_unusable);
  w.raw(",");
  w.key("target_invalid");
  w.integer(goals.target_invalid);
  w.raw(",");
  w.key("no_equipment");
  w.integer(goals.no_equipment);
  w.raw(",");
  w.key("no_usable_route");
  w.integer(goals.no_usable_route);
  w.raw(",");
  w.key("constrained");
  w.integer(goals.constrained);
  w.raw(",");
  w.key("conditional_ventilation");
  w.integer(goals.conditional_ventilation);
  w.raw(",");
  w.key("disabled");
  w.integer(goals.disabled);
  w.raw(",");
  w.key("ventilation_uncertain");
  w.integer(goals.ventilation_uncertain);
  w.raw("}");
}

inline void writeDecision(StatusJsonWriter& w, const CycleEvidence& evidence) noexcept {
  if (evidence.authoritative_ml &&
      (evidence.mode != climate::ClimatePolicyMode::MlActive || !evidence.ml_evaluated)) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("mode");
  w.token(policyName(evidence.mode));
  w.raw(",");
  w.key("authoritative_ml");
  w.boolean(evidence.authoritative_ml);
  w.raw(",");
  w.key("rule_safe");
  writeLevels(w, evidence.rule_safe);
  w.raw(",");
  w.key("ml_safe");
  evidence.ml_evaluated ? writeLevels(w, evidence.ml_safe) : w.null();
  w.raw(",");
  w.key("execution");
  writeExecution(w, evidence.execution);
  w.raw(",");
  w.key("arbitration_interventions");
  w.integer(evidence.arbitration_interventions);
  w.raw(",");
  w.key("safety_interventions");
  w.integer(evidence.safety_interventions);
  w.raw(",");
  w.key("rule_goals");
  writeGoalDiagnostics(w, evidence.rule_goals);
  w.raw(",");
  w.key("ml_goals");
  evidence.ml_evaluated ? writeGoalDiagnostics(w, evidence.ml_goals) : w.null();
  w.raw(",");
  w.key("runtime_status");
  w.token(runtimeName(evidence.result.runtime_status));
  w.raw("}");
}

inline void writeCycle(StatusJsonWriter& w, const CycleEvidence& evidence) noexcept {
  if ((!evidence.process_ran && evidence.result.input_sampled) ||
      (evidence.result.fail_safe_applied && !evidence.result.fail_safe_attempted)) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("input_sampled");
  w.boolean(evidence.result.input_sampled);
  w.raw(",");
  w.key("process_ran");
  w.boolean(evidence.process_ran);
  w.raw(",");
  w.key("input");
  evidence.process_ran ? writeControlInput(w, evidence.input) : w.null();
  w.raw(",");
  w.key("decision");
  evidence.process_ran ? writeDecision(w, evidence) : w.null();
  w.raw(",");
  w.key("io_status");
  w.token(loopName(evidence.result.io_status));
  w.raw(",");
  w.key("fail_safe_attempted");
  w.boolean(evidence.result.fail_safe_attempted);
  w.raw(",");
  w.key("fail_safe_applied");
  w.boolean(evidence.result.fail_safe_applied);
  w.raw("}");
}

} // namespace growbox::app::climate_io::runtime::admin
