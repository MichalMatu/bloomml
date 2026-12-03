#pragma once

#include "Stage13Weights.h"
#include "climate/ClimateRuntimeController.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace growbox::climate::inference {
namespace climate = growbox::climate;
namespace weights = stage13_fixture;
static_assert(climate::contract::kFeatureCount == 44U);
static_assert(climate::contract::kOutputCount == 6U);
static_assert(std::string_view(weights::contract_hash) ==
              std::string_view(climate::contract::kSchemaHash));

// Portable Stage13 provider; only explicitly opted-in Shadow/lab builds bind it.
class Stage13Inference final : public climate::ClimateInferenceProvider {
public:
  bool infer(const climate::ClimateFeatureVector& features,
             climate::ClimatePolicyRequest& output) noexcept override {
    output = {};
    for (auto v : features.values)
      if (!std::isfinite(v))
        return false;
    const auto h1 = dense<44, 32>(features.values, weights::w1, weights::b1);
    const auto h2 = dense<32, 32>(h1, weights::w2, weights::b2);
    auto logits = dense<32, 6, false>(h2, weights::w3, weights::b3);
    for (auto& v : logits) {
      if (!std::isfinite(v))
        return false;
      v = 1.0F / (1.0F + std::exp(-std::clamp(v, -60.0F, 60.0F)));
    }
    output = {logits[0], logits[1], logits[2], logits[3], logits[4], logits[5]};
    return true;
  }

private:
  template <std::size_t In, std::size_t Out, bool Relu = true>
  static std::array<float, Out> dense(const std::array<float, In>& x, const float (&w)[In * Out],
                                      const float (&b)[Out]) noexcept {
    std::array<float, Out> result{};
    for (std::size_t j = 0; j < Out; ++j) {
      float sum = b[j];
      for (std::size_t i = 0; i < In; ++i)
        sum += x[i] * w[i * Out + j];
      result[j] = Relu ? std::max(sum, 0.0F) : sum;
    }
    return result;
  }
};
} // namespace growbox::climate::inference
