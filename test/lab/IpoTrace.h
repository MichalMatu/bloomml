#pragma once

#include "IpoScenarioAdapters.h"
#include "climate/ClimateControlLoop.h"
#include "climate/output/OutputExecutionTelemetry.h"

#include <iostream>

namespace bloomml::test_lab {

// NDJSON records are test evidence, never runtime/physical authority.
// Integers use the production enum values; selected measurements are separate
// from raw scenario samples. Role order follows ClimatePolicyRequest.
inline void emitPolicy(const climate::ClimatePolicyRequest& p) {
  std::cout << '[' << p.heater << ',' << p.cooler << ',' << p.exhaust_fan << ',' << p.humidifier
            << ',' << p.dehumidifier << ',' << p.co2_doser << ']';
}

inline void emitTrace(const ScenarioFrame& frame, const io::ClimateInputSnapshot& input,
                      const climate::ClimateLoopResult& result,
                      const climate::ClimateRuntimeDecision& decision,
                      const output::OutputExecutionTelemetrySnapshot& snapshot) {
  std::cout << "{\"lab_trace_v\":1,\"scenario\":\"" << frame.id
            << "\",\"virtual_ms\":" << frame.time_ms << ",\"hour\":" << unsigned(frame.hour)
            << ",\"raw_input\":{\"temperature_c\":" << frame.temperature_c
            << ",\"temperature_age_ms\":" << frame.temperature_age_ms
            << ",\"rh_pct\":" << frame.humidity_pct << ",\"co2_ppm\":" << frame.co2_ppm
            << "},\"selected_valid\":[" << input.measurements.air_temperature_c.valid << ','
            << input.measurements.relative_humidity_pct.valid << ','
            << input.measurements.co2_ppm.valid << "],\"mode\":" << unsigned(decision.mode)
            << ",\"runtime_status\":" << unsigned(result.runtime_status)
            << ",\"io_status\":" << unsigned(result.io_status)
            << ",\"ml_evaluated\":" << decision.ml_evaluated
            << ",\"authoritative_ml\":" << decision.authoritative_ml << ",\"rule_safe\":";
  emitPolicy(decision.rule.safe);
  std::cout << ",\"ml_safe\":";
  if (decision.ml_evaluated)
    emitPolicy(decision.ml.safe);
  else
    std::cout << "null";
  std::cout << ",\"applied\":";
  emitPolicy(decision.applied);
  std::cout << ",\"execution_known_mask\":" << unsigned(decision.execution.known_mask)
            << ",\"endpoints\":[";
  for (unsigned i = 0; i < snapshot.endpoint_count; ++i) {
    const auto& e = snapshot.endpoints[i];
    if (i)
      std::cout << ',';
    std::cout << "{\"endpoint\":" << e.endpoint << ",\"control_active\":" << e.control.active
              << ",\"control_level\":" << e.control.level
              << ",\"schedule_active\":" << e.schedule.active
              << ",\"schedule_level\":" << e.schedule.level
              << ",\"safety_active\":" << e.safety_active
              << ",\"safety_override\":" << e.safety_override << ",\"resolved\":" << e.resolved
              << ",\"resolved_state\":" << unsigned(e.resolved_state)
              << ",\"held_by_dwell\":" << e.held_by_dwell
              << ",\"attempted_this_cycle\":" << e.attempted_this_cycle
              << ",\"transport_status\":" << unsigned(e.transport_status)
              << ",\"last_command_known\":" << e.last_command_known
              << ",\"last_command_state\":" << unsigned(e.last_command_state)
              << ",\"physical_state\":" << unsigned(e.physical_state)
              << ",\"physical_independent\":" << e.physical_independent << '}';
  }
  std::cout << "]}\n";
}
} // namespace bloomml::test_lab
