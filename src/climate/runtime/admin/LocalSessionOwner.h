#pragma once

#include "climate/runtime/admin/LocalLoginPolicy.h"
#include "climate/runtime/admin/SessionAdmissionMailbox.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

using LocalSessionToken = std::array<std::uint8_t, 32U>;

struct LoginObservation {
  std::uint64_t now_ms = 0U;
  // Zero means closed; each new protected service admission must be unique
  // and increasing, including restarts on the same station generation.
  std::uint64_t admission = 0U;
};

// One serialized authentication owner. Backend must outlive this object.
// The production backend must supply SDK credential verification, secure
// random tokens, constant-time equality and non-elidable memory clearing.
// No listener, credential enrollment, cookie parsing or transport here.
template <typename Backend> class LocalSessionOwner final {
public:
  explicit LocalSessionOwner(Backend& backend) noexcept : backend_(backend) {}
  ~LocalSessionOwner() {
    revoke();
  }
  LocalSessionOwner(const LocalSessionOwner&) = delete;
  LocalSessionOwner& operator=(const LocalSessionOwner&) = delete;

  template <typename ReadObservation>
  bool login(std::string_view password, const ReadObservation& read,
             LocalSessionToken& issued) noexcept {
    backend_.clear(issued);
    const auto before = read();
    refresh(before);
    if (epoch_ == std::numeric_limits<std::uint64_t>::max() ||
        !policy_.beginAttempt(before.now_ms, before.admission))
      return false;

    LocalSessionToken candidate{};
    const bool ready =
        backend_.verify(password) && backend_.generate(candidate) &&
        std::any_of(candidate.begin(), candidate.end(), [](auto byte) { return byte != 0U; }) &&
        (!active_ || !backend_.equal(candidate, token_));
    const auto after = read();
    const bool admitted = policy_.completeAttempt(after.now_ms, after.admission, ready);
    if (admitted && before.admission == after.admission) {
      backend_.clear(token_);
      token_ = candidate;
      issued = candidate;
      active_ = true;
      ++epoch_;
    } else {
      refresh(after);
    }
    backend_.clear(candidate);
    return admitted && before.admission == after.admission;
  }

  template <typename ReadObservation>
  bool authorize(const LocalSessionToken& supplied, const ReadObservation& read) noexcept {
    const auto before = read();
    if (!refresh(before))
      return false;
    const bool matches = backend_.equal(supplied, token_);
    const auto after = read();
    return refresh(after) && before.admission == after.admission && matches;
  }

  // Same serialized authentication owner only. Zero denotes no live session.
  // Every successful login changes the epoch, even on the same connection.
  std::uint64_t sessionEpoch(LoginObservation observation) noexcept {
    return refresh(observation) ? epoch_ : 0U;
  }

  SessionAdmission sessionAdmission(LoginObservation observation) noexcept {
    if (!refresh(observation))
      return {};
    return {epoch_, observation.admission, policy_.sessionDeadline()};
  }

  void revoke() noexcept {
    policy_.revoke();
    clearToken();
  }

private:
  bool refresh(LoginObservation observation) noexcept {
    if (!policy_.sessionWindow(observation.now_ms, observation.admission))
      clearToken();
    return active_;
  }

  void clearToken() noexcept {
    backend_.clear(token_);
    active_ = false;
  }

  Backend& backend_;
  LocalLoginPolicy policy_{};
  LocalSessionToken token_{};
  bool active_ = false;
  std::uint64_t epoch_ = 0U;
};

} // namespace growbox::app::climate_io::runtime::admin
