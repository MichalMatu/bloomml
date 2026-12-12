#include "climate/runtime/admin/StatusCycleJson.h"

#include <cstdlib>
#include <limits>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool condition) {
  if (!condition)
    std::abort();
}

void testCycle() {
  char buffer[4096]{};
  CycleEvidence evidence{};
  evidence.result.io_status = climate::ClimateLoopIoStatus::ActuatorFaultLatched;
  StatusJsonWriter no_step(buffer, sizeof(buffer));
  writeCycle(no_step, evidence);
  check(no_step.valid());
  check(std::strstr(buffer, "\"input\":null,\"decision\":null") != nullptr);

  evidence.process_ran = true;
  evidence.result.io_status = climate::ClimateLoopIoStatus::InputUnavailable;
  evidence.input.state.measurements.co2_ppm = {420.0F, false, 1U};
  evidence.execution.known_mask = climate::ClimateExecutionKnownHeater;
  StatusJsonWriter fallback(buffer, sizeof(buffer));
  writeCycle(fallback, evidence);
  check(fallback.valid());
  check(std::strstr(buffer, "\"co2_ppm\":{\"status\":\"invalid\",\"value\":null,\"age_ms\":1}") !=
        nullptr);
  check(std::strstr(buffer, "\"execution\":{\"heater\":0,\"cooler\":null") != nullptr);
  check(std::strstr(buffer, "\"ml_safe\":null") != nullptr);
  check(std::strstr(buffer, "\"ml_goals\":null") != nullptr);
  evidence.rule_goals.measurement_unusable = climate::GoalTemperature;
  evidence.ml_evaluated = true;
  evidence.ml_goals.no_equipment = climate::GoalHumidity;
  StatusJsonWriter goals(buffer, sizeof(buffer));
  writeCycle(goals, evidence);
  check(goals.valid());
  check(std::strstr(buffer, "\"rule_goals\":{\"unmet\":0,\"measurement_unusable\":1") != nullptr);
  check(std::strstr(buffer, "\"ml_goals\":{\"unmet\":0,\"measurement_unusable\":0,\"target_"
                            "invalid\":0,\"no_equipment\":2") != nullptr);
  evidence.ml_goals.no_equipment = 8U;
  StatusJsonWriter unknown(buffer, sizeof(buffer));
  writeCycle(unknown, evidence);
  check(!unknown.valid() && buffer[0] == '\0');
  evidence.ml_evaluated = false;

  evidence.input.targets.humidity_enabled = false;
  evidence.mode = climate::ClimatePolicyMode::MlShadow;
  evidence.result.runtime_status = climate::ClimateRuntimeStatus::MlUnsupportedGoals;
  StatusJsonWriter partial(buffer, sizeof(buffer));
  writeCycle(partial, evidence);
  check(partial.valid());
  check(std::strstr(buffer, "\"temperature_enabled\":true,\"humidity_enabled\":false") != nullptr);
  check(std::strstr(buffer, "\"runtime_status\":\"ml_unsupported_goals\"") != nullptr);

  evidence.input.targets.co2_ppm = std::numeric_limits<float>::infinity();
  StatusJsonWriter invalid(buffer, sizeof(buffer));
  writeCycle(invalid, evidence);
  check(!invalid.valid() && buffer[0] == '\0');
}
} // namespace

int main() {
  testCycle();
}
