#pragma once

#include "climate/runtime/admin/LocalSessionOwner.h"
#include "climate/runtime/admin/OwnerOutputMailbox.h"

namespace growbox::app::climate_io::runtime::admin {

// Canonical binary transcript, not raw object memory/JSON. The domain
// identifies exactly this operation. Bind every typed command field, service
// and per-session counter. No secret, password or bearer token on the wire.
struct OwnerOutputProof {
  std::uint64_t service{};
  std::uint64_t counter{};
  LocalSessionToken tag{};
};

inline constexpr std::string_view kOwnerOutputProofDomain = "BLOOMML-OWNER-OUTPUT-V1";
using OwnerOutputTranscript = std::array<char, kOwnerOutputProofDomain.size() + 8U * 8U + 4U>;

inline bool encodeOwnerOutputProof(const output::OwnerOutputCommand& command,
                                   const OwnerOutputProof& proof,
                                   OwnerOutputTranscript& bytes) noexcept {
  bytes = {};
  if (!proof.service || !proof.counter || !command.boot_id || !command.configuration_generation ||
      !command.session_epoch || !command.lifecycle_generation || !command.deadline_ms ||
      !output::isValidOutputEndpoint(command.endpoint) ||
      static_cast<unsigned>(command.role) >
          static_cast<unsigned>(output::OutputEndpointRole::Co2Doser) ||
      static_cast<unsigned>(command.action) >
          static_cast<unsigned>(output::OwnerOutputAction::ManualOn))
    return false;
  std::size_t n = 0U;
  for (const auto c : kOwnerOutputProofDomain)
    bytes[n++] = c;
  const auto u64 = [&](std::uint64_t v) {
    for (unsigned i = 0U; i < 8U; ++i)
      bytes[n++] = static_cast<char>((v >> (56U - 8U * i)) & 255U);
  };
  u64(proof.service);
  u64(command.session_epoch);
  u64(proof.counter);
  u64(command.boot_id);
  u64(command.configuration_generation);
  u64(command.lifecycle_generation);
  u64(command.expected_revision);
  u64(command.deadline_ms);
  bytes[n++] = static_cast<char>((command.endpoint >> 8U) & 255U);
  bytes[n++] = static_cast<char>(command.endpoint & 255U);
  bytes[n++] = static_cast<char>(command.role);
  bytes[n++] = static_cast<char>(command.action);
  return n == bytes.size();
}

// One serialized authentication publisher, then the existing command mailbox.
// The caller must parse a bounded, strict request before entering this method.
// No HTTP listener, provisioning channel or physical admission is added here.
template <typename Backend, typename ReadObservation>
bool submitAuthenticatedOwnerOutput(LocalSessionOwner<Backend>& session,
                                    SessionAdmissionMailbox& sessions, OwnerOutputMailbox& mailbox,
                                    const output::OwnerOutputCommand& command,
                                    const OwnerOutputProof& proof,
                                    const ReadObservation& read) noexcept {
  OwnerOutputTranscript transcript{};
  if (!encodeOwnerOutputProof(command, proof, transcript) ||
      !session.authorizeProof(std::string_view(transcript.data(), transcript.size()), proof.tag,
                              proof.service, command.session_epoch, proof.counter,
                              command.deadline_ms, read))
    return false;
  const auto live = read();
  sessions.publish(session.sessionAdmission(live));
  if (live.admission != proof.service || live.now_ms >= command.deadline_ms)
    return false;
  return mailbox.submit(command, sessions, proof.service, live.now_ms);
}

} // namespace growbox::app::climate_io::runtime::admin
