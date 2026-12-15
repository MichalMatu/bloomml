#pragma once

#include "climate/runtime/network/ShellyReadOnlyHttp.h"

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime {

enum class ShellyReadOnlyCompletion : std::uint8_t {
  Unavailable,
  Completed,
  Cancelled,
  Deadline,
  HttpFailure,
  InvalidReply
};

struct ShellyReadOnlyDiagnostic {
  ShellyReadOnlyCompletion completion = ShellyReadOnlyCompletion::Unavailable;
  ShellyReadOnlyHttpResult http = ShellyReadOnlyHttpResult::Ok;
};

// Single controller producer/consumer and one network worker. The target
// uses an ESP-IDF portMUX only for bounded metadata copies. No network I/O,
// clock callback, allocation or blocking operation runs inside the guard.
class ShellyReadOnlyMailbox final {
public:
  // Maximum queue age for a newly authorized write, separate from the
  // overall transaction deadline. Native scheduling qualification is required.
  static constexpr std::uint64_t kWriteDispatchLeaseMs = 250U;

  explicit ShellyReadOnlyMailbox(ShellyReadOnlyLocation location) noexcept
      : ShellyReadOnlyMailbox(ShellyReadOnlyTargets::single(location)) {}
  explicit ShellyReadOnlyMailbox(ShellyReadOnlyTargets targets,
                                 ShellyRpcAccess access = ShellyRpcAccess::ReadOnly) noexcept
      : targets_(targets), access_(access) {}

  bool idle() const noexcept {
    Guard guard(lock_);
    return state_ == State::Idle;
  }

  // Single producer, only when no queued/running/uncollected work exists.
  // Empty inventory removes all authority; never resets the token fence.
  bool replaceTargets(const ShellyReadOnlyTargets& targets) noexcept {
    if (targets.count != 0U && !targets.valid())
      return false;
    Guard guard(lock_);
    if (state_ != State::Idle)
      return false;
    targets_ = targets.count ? targets : ShellyReadOnlyTargets{};
    return true;
  }

  bool submit(const output::ShellyRpcRequest& request, std::uint64_t now_ms,
              std::uint64_t deadline_ms) noexcept {
    if (request.token == 0U || request.token > output::kShellyRpcMaxToken || now_ms >= deadline_ms)
      return false;
    Guard guard(lock_);
    if (state_ != State::Idle || request.token <= last_token_ ||
        !allowedShellyRpc(targets_, access_, request))
      return false;
    request_ = request;
    deadline_ms_ = deadline_ms;
    dispatch_deadline_ms_ = deadline_ms;
    if (request.method == output::ShellyRpcMethod::Set &&
        deadline_ms - now_ms > kWriteDispatchLeaseMs)
      dispatch_deadline_ms_ = now_ms + kWriteDispatchLeaseMs;
    last_token_ = request.token;
    cancelled_ = false;
    discard_ = false;
    state_ = State::Queued;
    return true;
  }

  void cancel(bool discard = false) noexcept {
    Guard guard(lock_);
    if (state_ == State::Idle)
      return;
    cancelled_ = true;
    discard_ = discard_ || discard;
    if (discard_ && state_ != State::Running)
      state_ = State::Idle;
  }

  bool poll(std::uint64_t now_ms, output::ShellyRpcResponse& response,
            ShellyReadOnlyDiagnostic* diagnostic = nullptr) noexcept {
    response = {};
    if (diagnostic)
      *diagnostic = {};
    Guard guard(lock_);
    if (state_ != State::Done)
      return false;
    response.token = request_.token;
    response.method = request_.method;
    auto result = diagnostic_;
    if (cancelled_)
      result = {ShellyReadOnlyCompletion::Cancelled};
    else if (now_ms >= deadline_ms_)
      result = {ShellyReadOnlyCompletion::Deadline};
    else
      response = response_;
    if (diagnostic)
      *diagnostic = result;
    state_ = State::Idle;
    return true;
  }

  template <typename Clock, typename Exchange>
  bool workOnce(Clock clock, Exchange exchange) noexcept {
    return workOnceDetailed(clock, [&](const auto& request, auto& response) {
      return exchange(request, response) ? ShellyReadOnlyHttpResult::Ok
                                         : ShellyReadOnlyHttpResult::TransportFailed;
    });
  }

  template <typename Clock, typename Exchange>
  bool workOnceDetailed(Clock clock, Exchange exchange) noexcept {
    output::ShellyRpcRequest request{};
    std::uint64_t deadline{};
    std::uint64_t dispatch_deadline{};
    {
      Guard guard(lock_);
      if (state_ != State::Queued)
        return false;
      if (cancelled_) {
        response_ = {};
        diagnostic_ = {ShellyReadOnlyCompletion::Cancelled};
        state_ = discard_ ? State::Idle : State::Done;
        return true;
      }
      // This is the dispatch boundary: cancellation before it suppresses
      // I/O; after it the in-flight effect may be uncertain.
      state_ = State::Running;
      request = request_;
      deadline = deadline_ms_;
      dispatch_deadline = dispatch_deadline_ms_;
    }
    output::ShellyRpcResponse candidate{};
    output::ShellyRpcResponse result{};
    result.token = request.token;
    result.method = request.method;
    ShellyReadOnlyDiagnostic diagnostic{ShellyReadOnlyCompletion::Deadline};
    if (clock() < dispatch_deadline) {
      const auto http = exchange(request, candidate);
      if (clock() < deadline) {
        if (http != ShellyReadOnlyHttpResult::Ok) {
          diagnostic = {ShellyReadOnlyCompletion::HttpFailure, http};
        } else if (candidate.ok && candidate.token == request.token &&
                   candidate.method == request.method &&
                   (output::isShellyDiscovery(request)
                        ? output::validShellyChannel(candidate.observed) &&
                              !candidate.observed.actuator &&
                              candidate.observed.component == request.target.component
                        : output::sameShellyChannel(candidate.observed, request.target))) {
          result = candidate;
          diagnostic = {ShellyReadOnlyCompletion::Completed};
        } else {
          diagnostic = {ShellyReadOnlyCompletion::InvalidReply};
        }
      }
    }
    {
      Guard guard(lock_);
      response_ = result;
      diagnostic_ = diagnostic;
      state_ = discard_ ? State::Idle : State::Done;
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
  ShellyReadOnlyTargets targets_;
  const ShellyRpcAccess access_;
  State state_{State::Idle};
  output::ShellyRpcRequest request_{};
  output::ShellyRpcResponse response_{};
  ShellyReadOnlyDiagnostic diagnostic_{};
  std::uint64_t deadline_ms_{};
  std::uint64_t dispatch_deadline_ms_{};
  std::uint64_t last_token_{};
  bool cancelled_{};
  bool discard_{};
};

} // namespace growbox::app::climate_io::runtime
