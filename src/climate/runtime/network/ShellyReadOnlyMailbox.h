#pragma once

#include "climate/runtime/network/ShellyReadOnlyHttp.h"

#include <atomic>

namespace growbox::app::climate_io::runtime {

// Single controller producer/consumer and one network worker. Only the
// controller accesses the cancellation flag. The atomic state publishes the
// immutable request and completion; no slot is reused before worker drain.
class ShellyReadOnlyMailbox final {
public:
  explicit ShellyReadOnlyMailbox(ShellyReadOnlyLocation location) noexcept : location_(location) {}

  bool idle() const noexcept {
    return state_.load(std::memory_order_acquire) == State::Idle;
  }

  bool submit(const output::ShellyRpcRequest& request, std::uint64_t now_ms,
              std::uint64_t deadline_ms) noexcept {
    if (!idle() || !validShellyReadOnlyLocation(location_) ||
        !output::sameShellyChannel(location_.channel, request.target) || request.token == 0U ||
        request.token > output::kShellyRpcMaxToken || request.token <= last_token_ ||
        now_ms >= deadline_ms ||
        (request.method != output::ShellyRpcMethod::GetDeviceInfo &&
         request.method != output::ShellyRpcMethod::GetStatus))
      return false;
    request_ = request;
    deadline_ms_ = deadline_ms;
    last_token_ = request.token;
    cancelled_ = false;
    state_.store(State::Queued, std::memory_order_release);
    return true;
  }

  // Controller only. A read may still be in flight, but its result will
  // never be delivered after cancellation. No new request until drain.
  void cancel() noexcept {
    if (!idle())
      cancelled_ = true;
  }

  bool poll(std::uint64_t now_ms, output::ShellyRpcResponse& response) noexcept {
    response = {};
    if (state_.load(std::memory_order_acquire) != State::Done)
      return false;
    response.token = request_.token;
    response.method = request_.method;
    if (!cancelled_ && now_ms < deadline_ms_)
      response = response_;
    state_.store(State::Idle, std::memory_order_release);
    return true;
  }

  // Network worker only. Exchange is deliberately never called by submit
  // or poll. Clock and exchange are injected for deterministic host tests.
  template <typename Clock, typename Exchange>
  bool workOnce(Clock clock, Exchange exchange) noexcept {
    State expected = State::Queued;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    output::ShellyRpcResponse candidate{};
    const auto request = request_;
    response_ = {};
    response_.token = request.token;
    response_.method = request.method;
    if (clock() < deadline_ms_ && exchange(request, candidate) && clock() < deadline_ms_ &&
        candidate.ok && candidate.token == request.token && candidate.method == request.method &&
        output::sameShellyChannel(candidate.observed, request.target))
      response_ = candidate;
    state_.store(State::Done, std::memory_order_release);
    return true;
  }

private:
  enum class State : unsigned { Idle, Queued, Running, Done };
  static_assert(std::atomic<State>::is_always_lock_free,
                "The control tick must not block on mailbox state");
  const ShellyReadOnlyLocation location_;
  std::atomic<State> state_{State::Idle};
  output::ShellyRpcRequest request_{};
  output::ShellyRpcResponse response_{};
  std::uint64_t deadline_ms_{};
  std::uint64_t last_token_{};
  bool cancelled_{};
};

} // namespace growbox::app::climate_io::runtime
