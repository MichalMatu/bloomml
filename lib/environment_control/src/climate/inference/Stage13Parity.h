#pragma once

#include "Stage13Inference.h"

#include <cstddef>
#include <iterator>

namespace growbox::climate::inference {

// Canonical fixture verification only; independent of live runtime counters.
struct Stage13ParityResult {
  std::size_t vectors{};
  float max_delta{};
  bool passed{};
};

inline Stage13ParityResult verifyStage13Canonical(ClimateInferenceProvider& provider) noexcept {
  constexpr std::size_t kInputs = contract::kFeatureCount;
  constexpr std::size_t kOutputs = contract::kOutputCount;
  constexpr std::size_t kVectors = 12U;
  constexpr float kTolerance = 2.0e-5F;
  static_assert(std::size(weights::features) == kVectors * kInputs);
  static_assert(std::size(weights::expected) == kVectors * kOutputs);
  Stage13ParityResult result{};
  for (std::size_t i = 0; i < kVectors; ++i) {
    ClimateFeatureVector features{};
    std::copy_n(weights::features + i * kInputs, kInputs, features.values.begin());
    ClimatePolicyRequest proposal{};
    if (!provider.infer(features, proposal))
      return result;
    const std::array<float, kOutputs> actual{proposal.heater,       proposal.cooler,
                                             proposal.exhaust_fan,  proposal.humidifier,
                                             proposal.dehumidifier, proposal.co2_doser};
    for (std::size_t j = 0; j < kOutputs; ++j) {
      const auto expected = weights::expected[i * kOutputs + j];
      if (!std::isfinite(actual[j]) || !std::isfinite(expected))
        return result;
      result.max_delta = std::max(result.max_delta, std::abs(actual[j] - expected));
    }
    ++result.vectors;
  }
  result.passed = result.max_delta <= kTolerance;
  return result;
}
} // namespace growbox::climate::inference
