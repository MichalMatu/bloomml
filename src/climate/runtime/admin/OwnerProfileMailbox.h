#pragma once
#include "climate/runtime/admin/IpoAdminApi.h"
#include <atomic>
#include <cstring>

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::string_view kOwnerProfileDomain = "BLOOMML-OWNER-PROFILE-V1";
inline constexpr std::size_t kOwnerProfileHeader =
    kOwnerProfileDomain.size() + 4U * 8U + 2U * 4U + 1U;
inline constexpr std::size_t kOwnerProfileMaxWire =
    kOwnerProfileHeader + profile::kMaximumIpoProfileJsonBytes + LocalSessionToken{}.size();

struct OwnerProfileProof {
  IpoAdminRequest request{};
  std::uint64_t counter{};
  LocalSessionToken tag{};
};

// Exact domain, fixed big-endian metadata and all body bytes are signed.
// No implicit operation, caller-supplied admission or unsigned JSON.
inline bool decodeOwnerProfileProof(std::string_view wire, OwnerProfileProof& proof) noexcept {
  proof = {};
  if (wire.size() < kOwnerProfileHeader + proof.tag.size() || wire.size() > kOwnerProfileMaxWire ||
      wire.substr(0, kOwnerProfileDomain.size()) != kOwnerProfileDomain)
    return false;
  std::size_t pos = kOwnerProfileDomain.size();
  const auto integer = [&](unsigned count) noexcept {
    std::uint64_t v{};
    for (unsigned i = 0; i < count; ++i)
      v = (v << 8U) | static_cast<unsigned char>(wire[pos++]);
    return v;
  };
  auto& r = proof.request;
  r.service = integer(8U);
  r.epoch = integer(8U);
  proof.counter = integer(8U);
  r.deadline_ms = integer(8U);
  r.base_generation = static_cast<std::uint32_t>(integer(4U));
  r.candidate_crc32 = static_cast<std::uint32_t>(integer(4U));
  const auto op = integer(1U);
  if (!r.service || !r.epoch || !proof.counter || !r.deadline_ms ||
      op > static_cast<unsigned>(IpoAdminOperation::EnrollShelly))
    return false;
  r.operation = static_cast<IpoAdminOperation>(op);
  r.body = wire.substr(pos, wire.size() - pos - proof.tag.size());
  if (r.operation == IpoAdminOperation::Preview) {
    if (r.body.empty() || r.base_generation || r.candidate_crc32)
      return false;
  } else if (r.operation == IpoAdminOperation::ObserveShelly ||
             r.operation == IpoAdminOperation::EnrollShelly) {
    if (r.body.size() != 24U || r.base_generation || r.candidate_crc32)
      return false;
  } else if (!r.body.empty() || (r.operation != IpoAdminOperation::Activate &&
                                 (r.base_generation || r.candidate_crc32)))
    return false;
  pos += r.body.size();
  for (auto& byte : proof.tag)
    byte = static_cast<std::uint8_t>(wire[pos++]);
  return pos == wire.size();
}

// Producer owns the PSRAM buffer only in Idle; main-owner reads it only
// in Running. A lost HTTP response never retries or frees a Running body.
class OwnerProfileMailbox final {
public:
  bool bind(char* buffer, std::size_t capacity) noexcept {
    if (buffer_ || !buffer || capacity < profile::kMaximumIpoProfileJsonBytes)
      return false;
    buffer_ = buffer;
    capacity_ = capacity;
    return true;
  }
  bool submit(const IpoAdminRequest& request, const SessionAdmissionMailbox& sessions,
              LoginObservation live) noexcept {
    if (!buffer_ || request.body.size() > capacity_ || request.service != live.admission ||
        !request.epoch || sessions.read(live.admission, live.now_ms) != request.epoch ||
        live.now_ms >= request.deadline_ms || state_.load(std::memory_order_acquire) != State::Idle)
      return false;
    if (!request.body.empty())
      std::memcpy(buffer_, request.body.data(), request.body.size());
    request_ = request;
    request_.body = std::string_view(buffer_, request.body.size());
    state_.store(request.operation == IpoAdminOperation::Quiesce ? State::QueuedPause
                                                                 : State::Queued,
                 std::memory_order_release);
    return true;
  }
  template <typename Read, typename Handle>
  bool service(const SessionAdmissionMailbox& sessions, const Read& read, const Handle& handle,
               bool transport_drained = true, bool pause_only_drain = false) noexcept {
    auto expected = state_.load(std::memory_order_acquire);
    if ((expected != State::Queued && expected != State::QueuedPause) ||
        (!transport_drained && (!pause_only_drain || expected == State::QueuedPause)))
      return false;
    if (!state_.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel))
      return false;
    const auto live = read();
    response_ = {};
    if (request_.service == live.admission && live.now_ms < request_.deadline_ms &&
        sessions.read(live.admission, live.now_ms) == request_.epoch)
      response_ = handle(request_);
    state_.store(State::Done, std::memory_order_release);
    return true;
  }
  OwnerOutputCollect collect(const SessionAdmissionMailbox& sessions, LoginObservation live,
                             IpoAdminResponse& response) noexcept {
    response = {};
    if (state_.load(std::memory_order_acquire) != State::Done)
      return OwnerOutputCollect::Pending;
    const bool ready = request_.service == live.admission && live.now_ms < request_.deadline_ms &&
                       sessions.read(live.admission, live.now_ms) == request_.epoch;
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
  char* buffer_{};
  std::size_t capacity_{};
  IpoAdminRequest request_{};
  IpoAdminResponse response_{};
};
} // namespace growbox::app::climate_io::runtime::admin
