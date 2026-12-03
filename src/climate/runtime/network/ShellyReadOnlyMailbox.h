#pragma once

#include "climate/runtime/network/ShellyReadOnlyHttp.h"

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime {

// Single controller producer/consumer and one network worker. The target
// uses an ESP-IDF portMUX only for bounded metadata copies. No network I/O,
// clock callback, allocation or blocking operation runs inside the guard.
class ShellyReadOnlyMailbox final {
public:
  explicit ShellyReadOnlyMailbox(ShellyReadOnlyLocation location) noexcept : location_(location) {}

  bool idle() const noexcept {
    Guard guard(lock_);
    return state_ == State::Idle;
  }

  bool submit(const output::ShellyRpcRequest& request, std::uint64_t now_ms,
              std::uint64_t deadline_ms) noexcept {
    if (!validShellyReadOnlyLocation(location_) ||
        !output::sameShellyChannel(location_.channel, request.target) || request.token == 0U ||
        request.token > output::kShellyRpcMaxToken || now_ms >= deadline_ms ||
        (request.method != output::ShellyRpcMethod::GetDeviceInfo &&
         request.method != output::ShellyRpcMethod::GetStatus))
      return false;
    Guard guard(lock_);
    if (state_ != State::Idle || request.token <= last_token_)
      return false;
    request_ = request;
    deadline_ms_ = deadline_ms;
    last_token_ = request.token;
    cancelled_ = false;
    state_ = State::Queued;
    return true;
  }

  void cancel() noexcept {
    Guard guard(lock_);
    if (state_ != State::Idle)
      cancelled_ = true;
  }

  bool poll(std::uint64_t now_ms, output::ShellyRpcResponse& response) noexcept {
    response = {};
    Guard guard(lock_);
    if (state_ != State::Done)
      return false;
    response.token = request_.token;
    response.method = request_.method;
    if (!cancelled_ && now_ms < deadline_ms_)
      response = response_;
    state_ = State::Idle;
    return true;
  }

  template <typename Clock, typename Exchange>
  bool workOnce(Clock clock, Exchange exchange) noexcept {
    output::ShellyRpcRequest request{};
    std::uint64_t deadline{};
    {
      Guard guard(lock_);
      if (state_ != State::Queued)
        return false;
      state_ = State::Running;
      request = request_;
      deadline = deadline_ms_;
    }
    output::ShellyRpcResponse candidate{};
    output::ShellyRpcResponse result{};
    result.token = request.token;
    result.method = request.method;
    if (clock() < deadline && exchange(request, candidate) && clock() < deadline && candidate.ok &&
        candidate.token == request.token && candidate.method == request.method &&
        output::sameShellyChannel(candidate.observed, request.target))
      result = candidate;
    {
      Guard guard(lock_);
      response_ = result;
      state_ = State::Done;
    }
    return true;
  }

private:
  enum class State : unsigned { Idle, Queued, Running, Done };
#ifdef ESP_PLATFORM
  using Lock = portMUX_TYPE;
  class Guard final {
  public:
    explicit Guard(Lock& lock) noexcept : lock_(lock) {
      portENTER_CRITICAL(&lock_);
    }
    ~Guard() {
      portEXIT_CRITICAL(&lock_);
    }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

  private:
    Lock& lock_;
  };
  mutable Lock lock_ = portMUX_INITIALIZER_UNLOCKED;
#else
  using Lock = std::mutex;
  using Guard = std::lock_guard<Lock>;
  mutable Lock lock_;
#endif
  const ShellyReadOnlyLocation location_;
  State state_{State::Idle};
  output::ShellyRpcRequest request_{};
  output::ShellyRpcResponse response_{};
  std::uint64_t deadline_ms_{};
  std::uint64_t last_token_{};
  bool cancelled_{};
};

} // namespace growbox::app::climate_io::runtime
