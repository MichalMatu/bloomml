#pragma once

#include "climate/inference/Stage13Parity.h"

#include <algorithm>
#include <cstdint>
#include <esp_timer.h>

namespace growbox::app::climate_io::runtime {

// Single control-task owner. No allocation, logging or hardware output in infer().
class Stage13ShadowProvider final : public ::growbox::climate::ClimateInferenceProvider {
public:
  struct Metrics {
    std::uint64_t calls{};
    std::uint64_t failures{};
    std::uint64_t total_us{};
    std::uint64_t max_us{};
    std::uint64_t last_us{};
  };

  bool infer(const ::growbox::climate::ClimateFeatureVector& features,
             ::growbox::climate::ClimatePolicyRequest& output) noexcept override {
    const auto start = esp_timer_get_time();
    const bool ok = provider_.infer(features, output);
    const auto elapsed = static_cast<std::uint64_t>(esp_timer_get_time() - start);
    ++metrics_.calls;
    if (!ok)
      ++metrics_.failures;
    metrics_.last_us = elapsed;
    metrics_.total_us += elapsed;
    metrics_.max_us = std::max(metrics_.max_us, elapsed);
    return ok;
  }

  const Metrics& metrics() const noexcept {
    return metrics_;
  }

  const ::growbox::climate::inference::Stage13ParityResult& canonicalParity() const noexcept {
    return canonical_parity_;
  }

private:
  ::growbox::climate::inference::Stage13Inference provider_{};
  // Runs once during test-only owner construction, not in the live inference path.
  const ::growbox::climate::inference::Stage13ParityResult canonical_parity_{
      ::growbox::climate::inference::verifyStage13Canonical(provider_)};
  Metrics metrics_{};
};
} // namespace growbox::app::climate_io::runtime
