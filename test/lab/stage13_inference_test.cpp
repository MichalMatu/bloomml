#include "Stage13Inference.h"

#include <cassert>
#include <iostream>
#include <limits>

using namespace bloomml::test_lab;

static std::array<float, 6> values(const climate::ClimatePolicyRequest& p) {
  return {p.heater, p.cooler, p.exhaust_fan, p.humidifier, p.dehumidifier, p.co2_doser};
}

int main() {
  Stage13Inference model;
  float max_delta = 0.0F;
  for (std::size_t i = 0; i < 12U; ++i) {
    climate::ClimateFeatureVector x{};
    std::copy_n(weights::features + i * 44U, 44U, x.values.begin());
    climate::ClimatePolicyRequest proposal{};
    assert(model.infer(x, proposal));
    const auto actual = values(proposal);
    for (std::size_t j = 0; j < actual.size(); ++j)
      max_delta = std::max(max_delta, std::abs(actual[j] - weights::expected[i * 6U + j]));
  }
  assert(max_delta <= 2.0e-5F);
  climate::ClimateFeatureVector bad{};
  bad.values[0] = std::numeric_limits<float>::quiet_NaN();
  climate::ClimatePolicyRequest invalid{};
  assert(!model.infer(bad, invalid));

  climate::ClimateRuntimeConfig cfg{};
  cfg.mode = climate::ClimatePolicyMode::MlShadow;
  climate::ClimateRuntimeController rule;
  climate::ClimateRuntimeController shadow(&model, cfg);
  climate::ClimateControllerInput input{};
  input.capabilities.exhaust_fan = true;
  input.capabilities.humidifier = true;
  input.state.measurements.relative_humidity_pct = {58.0F, true, 0U};
  input.state.measurements.co2_ppm = {900.0F, true, 0U};
  for (unsigned i = 0; i < 4U; ++i) {
    input.state.measurements.air_temperature_c = {24.0F + float(i), true, i == 2U ? 31000U : 0U};
    climate::ClimateRuntimeDecision a{}, b{};
    assert(rule.step(input, 1000U * (i + 1U), a) == climate::ClimateRuntimeStatus::Ok);
    assert(shadow.step(input, 1000U * (i + 1U), b) == climate::ClimateRuntimeStatus::Ok);
    assert(b.ml_evaluated && !b.authoritative_ml);
    assert(values(a.applied) == values(b.applied));
  }
  std::cout << "STAGE13_NUMPY_CPP_PASS vectors=12 max_delta=" << max_delta
            << " shadow_rule_frames=4\n";
}
