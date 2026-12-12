#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace growbox::climate {

// Allocation-free FP32 Ridge inference. Weights are row-major [feature][output].
// The caller owns model storage and passes immutable arrays; this helper owns no state.
template <std::size_t Features, std::size_t Outputs>
inline bool portableRidgePredict(const std::array<float, Features>& features,
                                 const std::array<float, Features * Outputs>& weights,
                                 const std::array<float, Outputs>& base,
                                 const std::array<float, Outputs>& outputScale,
                                 std::array<float, Outputs>& output) noexcept {
  for (const float value : features) {
    if (!std::isfinite(value))
      return false;
  }
  for (const float value : weights) {
    if (!std::isfinite(value))
      return false;
  }

  std::array<float, Outputs> candidate{};
  for (std::size_t column = 0; column < Outputs; ++column) {
    if (!std::isfinite(base[column]) || !std::isfinite(outputScale[column])) {
      return false;
    }
    float accumulator = 0.0F;
    for (std::size_t row = 0; row < Features; ++row) {
      accumulator += features[row] * weights[row * Outputs + column];
    }
    candidate[column] = base[column] + outputScale[column] * accumulator;
    if (!std::isfinite(candidate[column]))
      return false;
  }
  output = candidate;
  return true;
}

} // namespace growbox::climate
