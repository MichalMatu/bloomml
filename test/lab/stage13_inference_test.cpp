#include "Stage13Inference.h"
#include "climate/inference/Stage13Parity.h"

#include <cassert>
#include <iostream>
#include <limits>

using namespace bloomml::test_lab;

static std::array<float, 6> values(const climate::ClimatePolicyRequest& p) {
  return {p.heater, p.cooler, p.exhaust_fan, p.humidifier, p.dehumidifier, p.co2_doser};
}

int main() {
  Stage13Inference model;
  const auto parity = growbox::climate::inference::verifyStage13Canonical(model);
  assert(parity.passed && parity.vectors == 12U);
  class InvalidProvider final : public climate::ClimateInferenceProvider {
  public:
    bool infer(const climate::ClimateFeatureVector&,
               climate::ClimatePolicyRequest& p) noexcept override {
      p.heater = std::numeric_limits<float>::quiet_NaN();
      return true;
    }
  } invalid_provider;
  const auto failed = growbox::climate::inference::verifyStage13Canonical(invalid_provider);
  assert(!failed.passed && failed.vectors == 0U);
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
  std::cout << "STAGE13_NUMPY_CPP_PASS vectors=12 max_delta=" << parity.max_delta
            << " shadow_rule_frames=4\n";
}
