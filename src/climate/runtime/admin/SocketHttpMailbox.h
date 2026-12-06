#pragma once

#include "climate/runtime/admin/SocketApi.h"

#include <algorithm>
#include <atomic>

namespace growbox::app::climate_io::runtime::admin {

enum class SocketHttpResult : std::uint8_t { Pending, Ready, Rejected };
using SocketHttpResponseBuffer = std::array<char, SocketApi::kResponseBytes>;

// One serialized HTTP producer/reader and one existing commissioning owner.
// Only state is shared atomically. Payload ownership transfers with state;
// neither task accesses the other's payload until the transfer is published.
// No blocking, allocation or transport call in the mailbox itself.
class SocketHttpMailbox final {
public:
  // Response storage must outlive the mailbox and be exclusively owned by it.
  // Separate CPU-only bulk data from the atomic synchronization metadata.
  explicit SocketHttpMailbox(SocketHttpResponseBuffer& response) noexcept : response_(response) {}
  bool submit(bool post, std::string_view body, std::uint64_t admission, std::uint64_t now,
              std::uint64_t deadline) noexcept {
    if (admission == 0U || now >= deadline || body.size() > body_.size() ||
        (post ? body.empty() : !body.empty()) ||
        state_.load(std::memory_order_acquire) != State::Idle)
      return false;
    post_ = post;
    body_size_ = body.size();
    std::copy(body.begin(), body.end(), body_.begin());
    admission_ = admission;
    deadline_ = deadline;
    state_.store(State::Queued, std::memory_order_release);
    return true;
  }

  // Called on the socket owner before the bridge and maintenance tick.
  // Admission denotes the authenticated service/session epoch, not just Wi-Fi.
  bool service(SocketApi& api, std::uint64_t admission, std::uint64_t now) noexcept {
    auto expected = State::Queued;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    response_[0] = '\0';
    accepted_ = admission != 0U && admission == admission_ && now < deadline_;
    if (accepted_)
      result_ = api.handle(post_ ? "POST" : "GET", {body_.data(), body_size_}, response_.data(),
                           response_.size());
    body_.fill('\0');
    state_.store(State::Done, std::memory_order_release);
    return true;
  }

  // A timed-out HTTP request cannot be reused until the owner drains it.
  // A running owner action may already have reserved a command.
  SocketHttpResult collect(std::uint64_t admission, std::uint64_t now, char* response,
                           std::size_t capacity, SocketApiResult& result) noexcept {
    if (!response || capacity == 0U)
      return SocketHttpResult::Rejected;
    response[0] = '\0';
    if (state_.load(std::memory_order_acquire) != State::Done)
      return SocketHttpResult::Pending;
    const auto length = std::char_traits<char>::length(response_.data());
    const bool ready = accepted_ && admission != 0U && admission == admission_ && now < deadline_ &&
                       length < capacity;
    if (ready) {
      std::copy_n(response_.data(), length + 1U, response);
      result = result_;
    }
    state_.store(State::Idle, std::memory_order_release);
    return ready ? SocketHttpResult::Ready : SocketHttpResult::Rejected;
  }

  // The serialized HTTP owner can discard a finished abandoned response.
  bool discardDone() noexcept {
    auto expected = State::Done;
    return state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }

  // Cancels only a queued request. Once running, collect/drain is mandatory.
  bool cancelQueued() noexcept {
    auto expected = State::Queued;
    return state_.compare_exchange_strong(expected, State::Idle, std::memory_order_acq_rel);
  }

private:
  enum class State : std::uint8_t { Idle, Queued, Running, Done };
  std::atomic<State> state_{State::Idle};
  std::array<char, SocketApi::kBodyBytes> body_{};
  SocketHttpResponseBuffer& response_;
  std::size_t body_size_{};
  std::uint64_t admission_{};
  std::uint64_t deadline_{};
  SocketApiResult result_{SocketApiResult::Invalid};
  bool post_{};
  bool accepted_{};
};

} // namespace growbox::app::climate_io::runtime::admin
