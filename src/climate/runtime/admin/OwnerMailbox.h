#pragma once

#include "climate/output/control/OutputManualControl.h"
#include "climate/runtime/admin/IpoAdminApi.h"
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

inline constexpr std::size_t kProfileHeaderBytes = 5U;
inline constexpr std::size_t kProfileRequestBytes =
    kProfileHeaderBytes + profile::kMaximumIpoProfileJsonBytes;

inline bool decodeProfileRequest(std::string_view wire, IpoAdminRequest& request) noexcept {
  if (wire.size() < kProfileHeaderBytes || wire.size() > kProfileRequestBytes)
    return false;
  const auto operation = static_cast<unsigned char>(wire[0]);
  switch (static_cast<IpoAdminOperation>(operation)) {
  case IpoAdminOperation::Status:
  case IpoAdminOperation::Quiesce:
  case IpoAdminOperation::Resume:
  case IpoAdminOperation::EnrollShelly:
  case IpoAdminOperation::ActivateAndSave:
    break;
  default:
    return false;
  }
  const auto readU32 = [&](std::size_t offset) {
    std::uint32_t value{};
    for (std::size_t i = 0; i < 4U; ++i)
      value = (value << 8U) | static_cast<unsigned char>(wire[offset + i]);
    return value;
  };
  request = {static_cast<IpoAdminOperation>(operation), wire.substr(kProfileHeaderBytes),
             readU32(1U)};
  return true;
}

// One HTTP producer, one runtime owner, one outstanding request of either kind.
// Profile PSRAM remains producer-owned only in Idle; Running cannot be abandoned.
class OwnerMailbox final {
public:
  bool submit(const output::OwnerOutputCommand& command, std::uint64_t service,
              std::uint64_t now_ms) noexcept {
    if (!service || now_ms >= command.deadline_ms || command.deadline_ms - now_ms > 5000U ||
        !idle())
      return false;
    output_ = command;
    service_ = service;
    deadline_ = command.deadline_ms;
    state_.store(State::Output, std::memory_order_release);
    return true;
  }
  bool submit(const IpoAdminRequest& request, LocalRequestWindow live) noexcept {
    if (!request.service || request.service != live.service || live.now_ms >= request.deadline_ms ||
        !idle())
      return false;
    profile_ = request;
    service_ = request.service;
    deadline_ = request.deadline_ms;
    state_.store(request.operation == IpoAdminOperation::Quiesce ? State::Pause : State::Profile,
                 std::memory_order_release);
    return true;
  }

  bool service(output::OutputManualControl& owner, std::uint64_t service,
               output::OwnerOutputContext live) noexcept {
    return serviceQualified(owner, service, live, [](auto, auto) { return true; });
  }
  template <typename Qualified>
  bool serviceQualified(output::OutputManualControl& owner, std::uint64_t service,
                        output::OwnerOutputContext live, const Qualified& qualified) noexcept {
    auto expected = State::Output;
    if (!claim(expected))
      return false;
    current_ = service == service_ && live.now_ms < deadline_;
    live.output_admitted = live.output_admitted && qualified(output_.endpoint, output_.action);
    output_result_ =
        current_ ? owner.applyOwnerCommand(output_, live) : output::OwnerOutputResult{};
    state_.store(State::DoneOutput, std::memory_order_release);
    return true;
  }
  template <typename Read, typename Handle>
  bool service(const Read& read, const Handle& handle, bool transport_drained = true,
               bool pause_only_drain = false) noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    if ((expected != State::Profile && expected != State::Pause) ||
        (!transport_drained && (!pause_only_drain || expected == State::Pause)) || !claim(expected))
      return false;
    const auto live = read();
    current_ = live.service == service_ && live.now_ms < deadline_;
    profile_result_ = current_ ? handle(profile_) : IpoAdminResponse{};
    state_.store(State::DoneProfile, std::memory_order_release);
    return true;
  }

  OwnerOutputCollect collect(std::uint64_t service, std::uint64_t now_ms,
                             output::OwnerOutputResult& result) noexcept {
    return collectResult(State::DoneOutput, {now_ms, service}, output_result_, result);
  }
  OwnerOutputCollect collect(LocalRequestWindow live, IpoAdminResponse& response) noexcept {
    return collectResult(State::DoneProfile, live, profile_result_, response);
  }
  bool cancelQueued() noexcept {
    auto expected = State::Output;
    return state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }
  bool discardDone() noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    return (expected == State::DoneOutput || expected == State::DoneProfile) &&
           state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }
  void abandon() noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    if ((expected == State::Profile || expected == State::Pause) &&
        state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel))
      return;
    expected = State::DoneProfile;
    (void)state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }
  bool queued() const noexcept {
    const auto state = state_.load(std::memory_order_acquire);
    return state == State::Profile || state == State::Pause;
  }
  bool pauseQueued() const noexcept {
    return state_.load(std::memory_order_acquire) == State::Pause;
  }
  bool idle() const noexcept {
    return state_.load(std::memory_order_acquire) == State::Idle;
  }

private:
  enum class State : std::uint8_t {
    Idle,
    Output,
    Profile,
    Pause,
    Running,
    DoneOutput,
    DoneProfile
  };
  bool claim(State expected) noexcept {
    return state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel);
  }
  template <typename Result>
  OwnerOutputCollect collectResult(State done, LocalRequestWindow live, const Result& stored,
                                   Result& result) noexcept {
    result = {};
    if (state_.load(std::memory_order_acquire) != done)
      return OwnerOutputCollect::Pending;
    const bool ready = current_ && live.service == service_ && live.now_ms < deadline_;
    if (ready)
      result = stored;
    state_.store(State::Idle, std::memory_order_release);
    return ready ? OwnerOutputCollect::Ready : OwnerOutputCollect::Rejected;
  }
  std::atomic<State> state_{State::Idle};
  output::OwnerOutputCommand output_{};
  output::OwnerOutputResult output_result_{};
  IpoAdminRequest profile_{};
  IpoAdminResponse profile_result_{};
  std::uint64_t service_{};
  std::uint64_t deadline_{};
  bool current_{};
};

} // namespace growbox::app::climate_io::runtime::admin
