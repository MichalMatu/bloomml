#pragma once

#include "climate/runtime/admin/LocalSessionCrypto.h"
#include "climate/runtime/admin/OwnerOutputProof.h"
#include "climate/runtime/admin/OwnerProfileMailbox.h"
#include "climate/runtime/core/RuntimeOutputAdmission.h"
#include <mutex>

namespace growbox::app::climate_io::runtime::admin {

class LocalOwnerProofService final {
public:
  using Read = LoginObservation (*)(const void*) noexcept;
  LocalOwnerProofService(LocalSessionCrypto::EntropySource entropy, Read read,
                         const void* context) noexcept
      : crypto_(no_password_, entropy), session_(crypto_), read_(read), context_(context),
        ingress_{&mailbox_, &sessions_, service, this} {}
  LocalOwnerProofService(const LocalOwnerProofService&) = delete;
  LocalOwnerProofService& operator=(const LocalOwnerProofService&) = delete;

  // Trusted physical console only. Caller clears the returned secret after
  // writing directly to the trusted serial client, never to logs or HTTP.
  bool issuePhysical(LocalSessionToken& secret, SessionAdmission& admission,
                     std::uint64_t& now_ms) noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    crypto_.clear(secret);
    admission = {};
    now_ms = 0U;
    if (!read_ || !session_.issuePhysicalProof([&] { return read_(context_); }, secret))
      return false;
    const auto now = read_(context_);
    admission = session_.sessionAdmission(now);
    now_ms = now.now_ms;
    sessions_.publish(admission);
    if (!admission.epoch) {
      crypto_.clear(secret);
      return false;
    }
    return true;
  }

  void revoke() noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    session_.revoke();
    sessions_.publish({});
    (void)mailbox_.cancelQueued();
    (void)mailbox_.discardDone();
    profile_mailbox_.abandon();
  }

  bool submit(std::string_view wire, std::uint64_t listener_service) noexcept {
    output::OwnerOutputCommand command{};
    OwnerOutputProof proof{};
    if (!read_ || !decodeOwnerOutputProof(wire, command, proof) ||
        proof.service != listener_service)
      return false;
    std::lock_guard<std::mutex> guard(lock_);
    // Any old Done response belongs to a previous HTTP request; no retry.
    (void)mailbox_.discardDone();
    return submitAuthenticatedOwnerOutput(session_, sessions_, mailbox_, command, proof,
                                          [&] { return read_(context_); });
  }

  OwnerOutputCollect collect(std::uint64_t listener_service,
                             output::OwnerOutputResult& result) noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    if (!read_)
      return OwnerOutputCollect::Rejected;
    const auto live = read_(context_);
    sessions_.publish(session_.sessionAdmission(live));
    return mailbox_.collect(sessions_, listener_service == live.admission ? listener_service : 0U,
                            live.now_ms, result);
  }

  void abandon() noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    (void)mailbox_.cancelQueued();
    (void)mailbox_.discardDone();
  }

  bool bindProfileBuffer(char* buffer, std::size_t capacity) noexcept {
    return profile_mailbox_.bind(buffer, capacity);
  }
  const SessionAdmissionMailbox& sessions() const noexcept {
    return sessions_;
  }
  bool submitProfile(std::string_view wire, std::uint64_t listener_service) noexcept {
    OwnerProfileProof proof{};
    if (!read_ || !decodeOwnerProfileProof(wire, proof) ||
        proof.request.service != listener_service)
      return false;
    std::lock_guard<std::mutex> guard(lock_);
    const auto& r = proof.request;
    if (!session_.authorizeProof(wire.substr(0, wire.size() - proof.tag.size()), proof.tag,
                                 r.service, r.epoch, proof.counter, r.deadline_ms,
                                 [&] { return read_(context_); }))
      return false;
    const auto live = read_(context_);
    sessions_.publish(session_.sessionAdmission(live));
    profile_mailbox_.discardDone(); // never cancel a queued or Running request
    return profile_mailbox_.submit(r, sessions_, live);
  }
  bool profileWorkPending() const noexcept {
    return profile_mailbox_.queued();
  }
  bool profilePausePending() const noexcept {
    return profile_mailbox_.pauseQueued();
  }
  template <typename Handle>
  bool serviceProfile(const Handle& handle, bool transport_drained = true,
                      bool pause_only_drain = false) noexcept {
    // The mailbox's atomic queued state couples the operation class to
    // the claim, even when a producer abandons or replaces queued work.
    return read_ && profile_mailbox_.service(
                        sessions_, [&] { return read_(context_); }, handle, transport_drained,
                        pause_only_drain);
  }
  OwnerOutputCollect collectProfile(std::uint64_t listener_service,
                                    IpoAdminResponse& response) noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    if (!read_)
      return OwnerOutputCollect::Rejected;
    auto live = read_(context_);
    sessions_.publish(session_.sessionAdmission(live));
    if (live.admission != listener_service)
      live.admission = 0U;
    return profile_mailbox_.collect(sessions_, live, response);
  }
  void abandonProfile() noexcept {
    std::lock_guard<std::mutex> guard(lock_);
    profile_mailbox_.abandon();
  }

  const RuntimeOwnerCommandIngress& ingress() const noexcept {
    return ingress_;
  }

  void clear(LocalSessionToken& token) const noexcept {
    crypto_.clear(token);
  }

private:
  static std::uint64_t service(const void* context) noexcept {
    const auto& self = *static_cast<const LocalOwnerProofService*>(context);
    return self.read_ ? self.read_(self.context_).admission : 0U;
  }
  const LocalPasswordRecord no_password_{};
  LocalSessionCrypto crypto_;
  LocalSessionOwner<LocalSessionCrypto> session_;
  SessionAdmissionMailbox sessions_;
  OwnerOutputMailbox mailbox_;
  OwnerProfileMailbox profile_mailbox_;
  Read read_{};
  const void* context_{};
  RuntimeOwnerCommandIngress ingress_;
  std::mutex lock_;
};

} // namespace growbox::app::climate_io::runtime::admin
