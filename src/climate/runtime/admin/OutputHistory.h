#pragma once

#include "climate/output/OutputStateStore.h"
#include "climate/runtime/admin/MeasurementView.h"

namespace growbox::app::climate_io::runtime::admin {

// Historical command evidence is separate from independent physical feedback.
// This projection is called on the state store's owning task, never by HTTP.
struct OutputHistoryEntry {
  output::OutputEndpointId endpoint = output::kInvalidOutputEndpoint;
  bool has_attempt = false;
  output::BinaryOutputState attempted_state = output::BinaryOutputState::Off;
  output::OutputSource attempt_source = output::OutputSource::None;
  std::uint64_t attempted_ms = 0U;
  output::TxResult transport{};
  bool has_success = false;
  bool restored = false;
  output::BinaryOutputState successful_state = output::BinaryOutputState::Off;
  output::OutputSource successful_source = output::OutputSource::None;
  std::uint64_t successful_ms = 0U;
  output::PhysicalObservation physical{};
};

struct OutputHistory {
  bool available = false;
  std::uint64_t captured_ms = 0U;
  std::uint8_t count = 0U;
  std::array<OutputHistoryEntry, output::kOutputEndpointCapacity> entries{};
};

inline OutputHistory captureOutputHistory(const output::OutputStateStore& store,
                                          std::uint64_t now_ms) noexcept {
  OutputHistory result{};
  if (!store.valid() || now_ms > kMaxWireInteger ||
      store.configuredCount() > result.entries.size())
    return {};
  result.captured_ms = now_ms;
  for (std::size_t i = 0U; i < store.configuredCount(); ++i) {
    const auto* state = store.entryAt(i);
    if (state == nullptr || !state->configured || !output::isValidOutputEndpoint(state->endpoint))
      return {};
    auto& entry = result.entries[i];
    entry.endpoint = state->endpoint;
    if (state->has_attempt) {
      if (state->last_attempt_ms > now_ms)
        return {};
      entry.has_attempt = true;
      entry.attempted_state = state->last_attempt.state;
      entry.attempt_source = state->last_attempt.source;
      entry.attempted_ms = state->last_attempt_ms;
      entry.transport = state->last_transport;
    }
    if (state->has_successful_command) {
      if (!state->last_successful_restored && state->last_successful_ms > now_ms)
        return {};
      entry.has_success = true;
      entry.restored = state->last_successful_restored;
      entry.successful_state = state->last_successful_command.state;
      if (!entry.restored) {
        entry.successful_source = state->last_successful_command.source;
        entry.successful_ms = state->last_successful_ms;
      }
    }
    if (state->physical.has_independent_feedback &&
        state->physical.state != output::PhysicalOutputState::Unknown) {
      if (state->physical.observed_ms > now_ms)
        return {};
      entry.physical = state->physical;
    }
    ++result.count;
  }
  result.available = true;
  return result;
}

} // namespace growbox::app::climate_io::runtime::admin
