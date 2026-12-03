#pragma once

#include "climate/ClimateTypes.h"

#include <optional>

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::uint64_t kMaxWireInteger = 9'007'199'254'740'991ULL;

// Read-only projection of an existing measurement at its capture time.
// Missing and invalid readings cannot accidentally serialize fallback values.
struct MeasurementView {
  ::growbox::climate::MeasurementStatus status =
      ::growbox::climate::MeasurementStatus::Unavailable;
  std::optional<float> value{};
  std::optional<std::uint64_t> age_ms{};
};

// An empty outer optional indicates an unrepresentable wire integer or timeout.
// This is distinct from a representable measurement with unavailable evidence.
inline std::optional<MeasurementView>
projectMeasurement(const ::growbox::climate::MeasuredValue& measurement,
                   std::uint64_t timeout_ms) noexcept {
  using namespace ::growbox::climate;
  if (timeout_ms == 0U || timeout_ms > kMaxWireInteger)
    return std::nullopt;

  MeasurementView result{};
  result.status = measurementStatus(measurement, timeout_ms);
  if (result.status == MeasurementStatus::Unavailable)
    return result;
  if (measurement.age_ms > kMaxWireInteger)
    return std::nullopt;

  result.age_ms = measurement.age_ms;
  if (result.status == MeasurementStatus::Fresh || result.status == MeasurementStatus::Stale)
    result.value = measurement.value;
  return result;
}

} // namespace growbox::app::climate_io::runtime::admin
