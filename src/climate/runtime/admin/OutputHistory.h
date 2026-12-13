#pragma once

#include "climate/output/OutputStateStore.h"
#include "climate/output/policy/OutputPolicyConfig.h"
#include "climate/output/supervisor/OutputSupervisorResolver.h"

#include "climate/runtime/admin/MeasurementView.h"
#include <cmath>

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
  bool has_requested = false;
  float requested_level = 0.0F;
  output::OutputSource requested_source = output::OutputSource::None;
  // Owner intent only: never a relay observation or a command grant.
  enum class ControlMode : std::uint8_t { Unavailable, Locked, Auto, Manual };
  ControlMode control_mode = ControlMode::Unavailable;
  output::BinaryOutputState manual_requested = output::BinaryOutputState::Off;
  // Exact configured RF preset from the composed equipment, not a draft
  // or proof of hardware admission. Zero means no published RF binding.
  std::uint8_t rf_slot = 0U;
  output::OutputEndpointRole rf_role = output::OutputEndpointRole::ExhaustFan;
  std::uint32_t rf_min_on_ms = 0U;
  std::uint32_t rf_min_off_ms = 0U;
  bool has_resolved = false;
  output::BinaryOutputState resolved_state = output::BinaryOutputState::Off;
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
  if (!store.valid() || now_ms > kMaxWireInteger || store.configuredCount() > result.entries.size())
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

// The caller supplies only a resolution known to belong to this cycle.
// Validate the complete endpoint set before attaching any current intent.
inline bool attachOutputResolution(OutputHistory& history,
                                   const output::OutputSupervisorResolution& resolution) noexcept {
  if (!history.available || history.count > history.entries.size() ||
      resolution.endpoint_count != history.count)
    return false;
  std::array<std::size_t, output::kOutputEndpointCapacity> positions{};
  std::array<bool, output::kOutputEndpointCapacity> seen{};
  for (std::size_t i = 0U; i < resolution.endpoint_count; ++i) {
    const auto& item = resolution.endpoints[i];
    std::size_t index = 0U;
    while (index < history.count && history.entries[index].endpoint != item.endpoint)
      ++index;
    if (index == history.count || seen[index])
      return false;
    if (item.has_selected_input &&
        (!std::isfinite(item.requested_level) || item.requested_level < 0.0F ||
         item.requested_level > 1.0F || item.source == output::OutputSource::None))
      return false;
    if (item.has_resolved_state && item.resolved_state != output::BinaryOutputState::On &&
        item.resolved_state != output::BinaryOutputState::Off)
      return false;
    seen[index] = true;
    positions[i] = index;
  }
  for (std::size_t i = 0U; i < resolution.endpoint_count; ++i) {
    const auto& item = resolution.endpoints[i];
    auto& entry = history.entries[positions[i]];
    entry.has_requested = item.has_selected_input;
    entry.requested_level = item.has_selected_input ? item.requested_level : 0.0F;
    entry.requested_source = item.has_selected_input ? item.source : output::OutputSource::None;
    entry.has_resolved = item.has_resolved_state;
    entry.resolved_state =
        item.has_resolved_state ? item.resolved_state : output::BinaryOutputState::Off;
  }
  return true;
}

} // namespace growbox::app::climate_io::runtime::admin
