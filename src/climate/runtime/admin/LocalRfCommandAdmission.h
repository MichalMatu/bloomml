#pragma once

#include "climate/rf433/ClimateRf433EndpointRegistry.h"
#include "climate/runtime/admin/SocketApi.h"

#include <limits>
#include <string_view>

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime::admin {

// LAB-only explicit local approval, not network authentication. A trusted
// local operator arms exactly one endpoint/state for at most 15 seconds.
// An HTTP caller cannot broaden the command or arm this object. HTTP still
// needs host/origin and live listener checks, and the existing maintenance
// owner independently enforces readiness and the hard safety envelope.
class LocalRfCommandAdmission final {
public:
  static constexpr std::uint64_t kLifetimeMs = 15'000U;

  bool arm(output::OutputEndpointId endpoint, output::BinaryOutputState state,
           std::uint64_t service, std::uint64_t now) noexcept {
    const auto body = commandBody(endpoint, state);
    Guard guard(lock_);
    if (body.empty() || service == 0U ||
        now > std::numeric_limits<std::uint64_t>::max() - kLifetimeMs ||
        sequence_ == std::numeric_limits<std::uint64_t>::max() || live(service, now))
      return false;
    body_ = body;
    service_ = service;
    issued_ms_ = now;
    deadline_ms_ = now + kLifetimeMs;
    epoch_ = ++sequence_;
    consumed_ = false;
    return true;
  }

  // Serialized HTTP ingress: consume before mailbox submission, even if the
  // mailbox is busy. No retry or restoration of a spent approval.
  std::uint64_t reserve(std::string_view body, std::uint64_t service, std::uint64_t now) noexcept {
    Guard guard(lock_);
    if (!live(service, now) || consumed_ || body != body_)
      return 0U;
    consumed_ = true;
    return epoch_;
  }

  // Owner rechecks the same grant immediately before the maintenance tick.
  // A reserved grant remains valid only until expiry/revocation/listener loss.
  std::uint64_t read(std::uint64_t service, std::uint64_t now) const noexcept {
    Guard guard(lock_);
    return live(service, now) ? epoch_ : 0U;
  }

  void revoke() noexcept {
    Guard guard(lock_);
    epoch_ = 0U;
    body_ = {};
    consumed_ = true;
  }

private:
  static std::string_view commandBody(output::OutputEndpointId endpoint,
                                      output::BinaryOutputState state) noexcept {
    using State = output::BinaryOutputState;
    if (state != State::On && state != State::Off)
      return {};
    const bool on = state == State::On;
    switch (endpoint) {
    case rf433::kRemoteSocket1ClimateEndpoint:
      return on ? R"({"id":"rf433-1","action":"set","state":"on"})"
                : R"({"id":"rf433-1","action":"set","state":"off"})";
    case rf433::kRemoteSocket2ClimateEndpoint:
      return on ? R"({"id":"rf433-2","action":"set","state":"on"})"
                : R"({"id":"rf433-2","action":"set","state":"off"})";
    case rf433::kRemoteSocket3ClimateEndpoint:
      return on ? R"({"id":"rf433-3","action":"set","state":"on"})"
                : R"({"id":"rf433-3","action":"set","state":"off"})";
    default:
      return {};
    }
  }

  bool live(std::uint64_t service, std::uint64_t now) const noexcept {
    return epoch_ != 0U && service != 0U && service == service_ && now >= issued_ms_ &&
           now < deadline_ms_;
  }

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
  mutable Lock lock_{};
#endif
  std::string_view body_{};
  std::uint64_t sequence_{};
  std::uint64_t epoch_{};
  std::uint64_t service_{};
  std::uint64_t issued_ms_{};
  std::uint64_t deadline_ms_{};
  bool consumed_{true};
};

} // namespace growbox::app::climate_io::runtime::admin
