#pragma once
#include "climate/runtime/admin/IpoAdminApi.h"
#include "climate/runtime/admin/OwnerOutputMailbox.h"
#include <atomic>

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::size_t kProfileHeaderBytes = 9U;
inline constexpr std::size_t kProfileRequestBytes =
    kProfileHeaderBytes + profile::kMaximumIpoProfileJsonBytes;

inline bool decodeProfileRequest(std::string_view wire, IpoAdminRequest& request) noexcept {
  if (wire.size() < kProfileHeaderBytes || wire.size() > kProfileRequestBytes)
    return false;
  const auto operation = static_cast<unsigned char>(wire[0]);
  switch (static_cast<IpoAdminOperation>(operation)) {
  case IpoAdminOperation::Status:
  case IpoAdminOperation::Preview:
  case IpoAdminOperation::Quiesce:
  case IpoAdminOperation::Resume:
  case IpoAdminOperation::ObserveShelly:
  case IpoAdminOperation::EnrollShelly:
  case IpoAdminOperation::ActivateAndSave:
  case IpoAdminOperation::ConfirmRfOff:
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
             readU32(1U), readU32(5U)};
  return true;
}

// Producer owns the PSRAM buffer only in Idle; main-owner reads it only
// in Running. A lost HTTP response never retries or frees a Running body.
class OwnerProfileMailbox final {
public:
  bool submit(const IpoAdminRequest& request, LocalRequestWindow live) noexcept {
    if (!request.service || request.service != live.service || live.now_ms >= request.deadline_ms ||
        !idle())
      return false;
    request_ = request;
    state_.store(request.operation == IpoAdminOperation::Quiesce ? State::QueuedPause
                                                                 : State::Queued,
                 std::memory_order_release);
    return true;
  }
  template <typename Read, typename Handle>
  bool service(const Read& read, const Handle& handle, bool transport_drained = true,
               bool pause_only_drain = false) noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    if ((expected != State::Queued && expected != State::QueuedPause) ||
        (!transport_drained && (!pause_only_drain || expected == State::QueuedPause)))
      return false;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    const auto live = read();
    response_ = {};
    if (request_.service == live.service && live.now_ms < request_.deadline_ms)
      response_ = handle(request_);
    state_.store(State::Done, std::memory_order_release);
    return true;
  }
  OwnerOutputCollect collect(LocalRequestWindow live, IpoAdminResponse& response) noexcept {
    response = {};
    if (state_.load(std::memory_order_acquire) != State::Done)
      return OwnerOutputCollect::Pending;
    const bool ready = request_.service == live.service && live.now_ms < request_.deadline_ms;
    if (ready)
      response = response_;
    state_.store(State::Idle, std::memory_order_release);
    return ready ? OwnerOutputCollect::Ready : OwnerOutputCollect::Rejected;
  }
  void discardDone() noexcept {
    auto expected = State::Done;
    (void)state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }
  void abandon() noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    if ((expected == State::Queued || expected == State::QueuedPause) &&
        state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel))
      return;
    expected = State::Done;
    (void)state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }
  bool queued() const noexcept {
    const auto state = state_.load(std::memory_order_acquire);
    return state == State::Queued || state == State::QueuedPause;
  }
  bool pauseQueued() const noexcept {
    return state_.load(std::memory_order_acquire) == State::QueuedPause;
  }
  bool idle() const noexcept {
    return state_.load(std::memory_order_acquire) == State::Idle;
  }

private:
  enum class State : std::uint8_t { Idle, Queued, QueuedPause, Running, Done };
  std::atomic<State> state_{State::Idle};
  IpoAdminRequest request_{};
  IpoAdminResponse response_{};
};
} // namespace growbox::app::climate_io::runtime::admin
