#pragma once

#include "climate/output/control/OutputManualControl.h"
#include "climate/runtime/admin/SessionAdmissionMailbox.h"

#include <atomic>

namespace growbox::app::climate_io::runtime::admin {

enum class OwnerOutputCollect : std::uint8_t { Pending, Ready, Rejected };

// One authenticated serialized request producer and one existing control-cycle
// owner. This is not a listener, authentication mechanism or physical admission.
// The producer must have authenticated the particular request, not merely
// observed that some other client's session is active.
class OwnerOutputMailbox final {
public:
  bool submit(const output::OwnerOutputCommand& command, const SessionAdmissionMailbox& sessions,
              std::uint64_t service, std::uint64_t now_ms) noexcept {
    const auto epoch = sessions.read(service, now_ms);
    if (!epoch || command.session_epoch != epoch || now_ms >= command.deadline_ms ||
        command.deadline_ms - now_ms > 5000U ||
        state_.load(std::memory_order_acquire) != State::Idle)
      return false;
    command_ = command;
    service_ = service;
    state_.store(State::Queued, std::memory_order_release);
    return true;
  }

  // The runtime supplies live boot/configuration/admission truth. Session
  // epoch is always read again from the authentication publisher.
  bool service(output::OutputManualControl& owner, const SessionAdmissionMailbox& sessions,
               std::uint64_t service, output::OwnerOutputContext live) noexcept {
    return serviceQualified(owner, sessions, service, live, [](auto, auto) { return true; });
  }

  // Existing runtime owner checks the actual endpoint after claiming the
  // queued request. A globally ready transport is not endpoint admission.
  template <typename Qualified>
  bool serviceQualified(output::OutputManualControl& owner, const SessionAdmissionMailbox& sessions,
                        std::uint64_t service, output::OwnerOutputContext live,
                        const Qualified& qualified) noexcept {
    auto expected = State::Queued;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    live.session_epoch = service == service_ ? sessions.read(service, live.now_ms) : 0U;
    authorized_ = live.session_epoch != 0U && live.session_epoch == command_.session_epoch &&
                  live.now_ms < command_.deadline_ms;
    live.output_admitted = live.output_admitted && qualified(command_.endpoint, command_.action);
    result_ = authorized_ ? owner.applyOwnerCommand(command_, live) : output::OwnerOutputResult{};
    state_.store(State::Done, std::memory_order_release);
    return true;
  }

  // Ready means a typed owner decision, not a physical readback. A lost
  // response never permits automatic retry; reload current owner state.
  OwnerOutputCollect collect(const SessionAdmissionMailbox& sessions, std::uint64_t service,
                             std::uint64_t now_ms, output::OwnerOutputResult& result) noexcept {
    result = {};
    if (state_.load(std::memory_order_acquire) != State::Done)
      return OwnerOutputCollect::Pending;
    const auto epoch = sessions.read(service, now_ms);
    const bool ready = authorized_ && service == service_ && epoch != 0U &&
                       epoch == command_.session_epoch && now_ms < command_.deadline_ms;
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
  bool authorized_{};
};

} // namespace growbox::app::climate_io::runtime::admin
