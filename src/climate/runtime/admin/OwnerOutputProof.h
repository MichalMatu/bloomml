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

// Wire format: exact canonical transcript followed by the 32-byte HMAC.
// Fixed-size binary input prevents JSON duplicate/ambiguous numeric fields.
inline constexpr std::size_t kOwnerOutputWireBytes =
    OwnerOutputTranscript{}.size() + LocalSessionToken{}.size();

inline bool decodeOwnerOutputProof(std::string_view wire, output::OwnerOutputCommand& command,
                                   OwnerOutputProof& proof) noexcept {
  command = {};
  proof = {};
  if (wire.size() != kOwnerOutputWireBytes ||
      wire.substr(0U, kOwnerOutputProofDomain.size()) != kOwnerOutputProofDomain)
    return false;
  std::size_t n = kOwnerOutputProofDomain.size();
  const auto u64 = [&]() noexcept {
    std::uint64_t value{};
    for (unsigned i = 0U; i < 8U; ++i)
      value = (value << 8U) | static_cast<unsigned char>(wire[n++]);
    return value;
  };
  proof.service = u64();
  command.session_epoch = u64();
  proof.counter = u64();
  command.boot_id = u64();
  command.configuration_generation = u64();
  command.lifecycle_generation = u64();
  command.expected_revision = u64();
  command.deadline_ms = u64();
  const auto hi = static_cast<unsigned char>(wire[n++]);
  const auto lo = static_cast<unsigned char>(wire[n++]);
  command.endpoint = static_cast<output::OutputEndpointId>((hi << 8U) | lo);
  command.role = static_cast<output::OutputEndpointRole>(static_cast<unsigned char>(wire[n++]));
  command.action = static_cast<output::OwnerOutputAction>(static_cast<unsigned char>(wire[n++]));
  for (auto& byte : proof.tag)
    byte = static_cast<std::uint8_t>(wire[n++]);
  OwnerOutputTranscript encoded{};
  return n == wire.size() && encodeOwnerOutputProof(command, proof, encoded) &&
         wire.substr(0U, encoded.size()) == std::string_view(encoded.data(), encoded.size());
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
