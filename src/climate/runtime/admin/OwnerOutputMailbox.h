#pragma once

#include "climate/output/control/OutputManualControl.h"
#include <string_view>

#include <atomic>

namespace growbox::app::climate_io::runtime::admin {

enum class OwnerOutputCollect : std::uint8_t { Pending, Ready, Rejected };

inline constexpr std::size_t kOutputRequestBytes = 36U;

inline bool decodeOutputRequest(std::string_view wire,
                                output::OwnerOutputCommand& command) noexcept {
  if (wire.size() != kOutputRequestBytes)
    return false;
  std::size_t offset{};
  const auto read = [&](std::size_t bytes) {
    std::uint64_t value{};
    for (std::size_t i = 0; i < bytes; ++i)
      value = (value << 8U) | static_cast<unsigned char>(wire[offset++]);
    return value;
  };
  command = {};
  command.boot_id = read(8U);
  command.configuration_generation = read(8U);
  command.lifecycle_generation = read(8U);
  command.expected_revision = read(8U);
  command.endpoint = static_cast<output::OutputEndpointId>(read(2U));
  const auto role = read(1U);
  const auto action = read(1U);
  if (!command.boot_id || !command.configuration_generation || !command.lifecycle_generation ||
      !output::isValidOutputEndpoint(command.endpoint) ||
      role > static_cast<unsigned>(output::OutputEndpointRole::Co2Doser) ||
      action > static_cast<unsigned>(output::OwnerOutputAction::ManualOn))
    return false;
  command.role = static_cast<output::OutputEndpointRole>(role);
  command.action = static_cast<output::OwnerOutputAction>(action);
  return true;
}

// One serialized HTTP producer and the existing control-cycle owner.
class OwnerOutputMailbox final {
public:
  bool submit(const output::OwnerOutputCommand& command, std::uint64_t service,
              std::uint64_t now_ms) noexcept {
    if (!service || now_ms >= command.deadline_ms || command.deadline_ms - now_ms > 5000U ||
        state_.load(std::memory_order_acquire) != State::Idle)
      return false;
    command_ = command;
    service_ = service;
    state_.store(State::Queued, std::memory_order_release);
    return true;
  }

  // The runtime supplies live boot, configuration and endpoint state.
  bool service(output::OutputManualControl& owner, std::uint64_t service,
               output::OwnerOutputContext live) noexcept {
    return serviceQualified(owner, service, live, [](auto, auto) { return true; });
  }

  // Existing runtime owner checks the actual endpoint after claiming the
  // queued request. A globally ready transport is not endpoint admission.
  template <typename Qualified>
  bool serviceQualified(output::OutputManualControl& owner, std::uint64_t service,
                        output::OwnerOutputContext live, const Qualified& qualified) noexcept {
    auto expected = State::Queued;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    current_ = service == service_ && live.now_ms < command_.deadline_ms;
    live.output_admitted = live.output_admitted && qualified(command_.endpoint, command_.action);
    result_ = current_ ? owner.applyOwnerCommand(command_, live) : output::OwnerOutputResult{};
    state_.store(State::Done, std::memory_order_release);
    return true;
  }

  // Ready means a typed owner decision, not a physical readback. A lost
  // response never permits automatic retry; reload current owner state.
  OwnerOutputCollect collect(std::uint64_t service, std::uint64_t now_ms,
                             output::OwnerOutputResult& result) noexcept {
    result = {};
    if (state_.load(std::memory_order_acquire) != State::Done)
      return OwnerOutputCollect::Pending;
    const bool ready = current_ && service == service_ && now_ms < command_.deadline_ms;
    if (ready)
      result = result_;
    state_.store(State::Idle, std::memory_order_release);
    return ready ? OwnerOutputCollect::Ready : OwnerOutputCollect::Rejected;
  }

  bool cancelQueued() noexcept {
    auto expected = State::Queued;
    return state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }

  bool discardDone() noexcept {
    auto expected = State::Done;
    return state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }

private:
  enum class State : std::uint8_t { Idle, Queued, Running, Done };
  std::atomic<State> state_{State::Idle};
  output::OwnerOutputCommand command_{};
  output::OwnerOutputResult result_{};
  std::uint64_t service_{};
  bool current_{};
};

} // namespace growbox::app::climate_io::runtime::admin
