#include "Stage13Inference.h"

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace {
using namespace bloomml::test_lab;
constexpr std::size_t kVectors = 12U;
constexpr std::size_t kSamples = 1200U;
constexpr float kTolerance = 2.0e-5F;
std::array<std::int64_t, kSamples> durations{};

std::array<float, 6> values(const climate::ClimatePolicyRequest& p) {
  return {p.heater, p.cooler, p.exhaust_fan, p.humidifier, p.dehumidifier, p.co2_doser};
}

void benchmark() {
  Stage13Inference model;
  float max_delta = 0.0F;
  const auto heap_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const auto psram_before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  for (std::size_t i = 0; i < durations.size(); ++i) {
    const auto index = i % kVectors;
    climate::ClimateFeatureVector features{};
    std::copy_n(weights::features + index * 44U, 44U, features.values.begin());
    climate::ClimatePolicyRequest proposal{};
    const auto start = esp_timer_get_time();
    const bool ok = model.infer(features, proposal);
    durations[i] = esp_timer_get_time() - start;
    if (!ok) {
      std::printf("STAGE13_ESP32_FAIL inference=%zu\n", i);
      return;
    }
    const auto actual = values(proposal);
    for (std::size_t j = 0; j < actual.size(); ++j) {
      if (!std::isfinite(actual[j])) {
        std::printf("STAGE13_ESP32_FAIL nonfinite\n");
        return;
      }
      max_delta = std::max(max_delta, std::abs(actual[j] - weights::expected[index * 6U + j]));
    }
    // Yield periodically; no tight infinite loop or hardware I/O.
    if ((i + 1U) % kVectors == 0U)
      vTaskDelay(1);
  }
  std::sort(durations.begin(), durations.end());
  std::printf("STAGE13_ESP32_RESULT contract=%s samples=%zu max_delta=%.9g "
              "p50_us=%lld p95_us=%lld p99_us=%lld max_us=%lld "
              "internal_before=%zu internal_after=%zu psram_before=%zu psram_after=%zu "
              "stack_min_free_bytes=%u parity=%s\n",
              weights::contract_hash, durations.size(), static_cast<double>(max_delta),
              static_cast<long long>(durations[599]), static_cast<long long>(durations[1139]),
              static_cast<long long>(durations[1187]), static_cast<long long>(durations.back()),
              heap_before, heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
              psram_before, heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
              static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
              max_delta <= kTolerance ? "PASS" : "FAIL");
}
} // namespace

extern "C" void app_main() {
  benchmark();
}
