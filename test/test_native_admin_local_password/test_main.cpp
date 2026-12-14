#include "climate/runtime/admin/LocalOwnerProofService.h"
#include "climate/runtime/admin/LocalSessionCrypto.h"
#include "climate/runtime/admin/OwnerOutputProof.h"
#include <cassert>
#include <mbedtls/md.h>
#include <string>
using namespace growbox::app::climate_io::runtime::admin;
// Synthetic host entropy fixture only. Never used in firmware.
bool fixtureEntropy(LocalSessionToken& token) noexcept {
  token.fill(7U);
  return true;
}
bool failingEntropy(LocalSessionToken& token) noexcept {
  token.fill(9U);
  return false;
}
bool fixtureSalt(std::array<std::uint8_t, 16U>& salt) noexcept {
  for (std::size_t i = 0; i < salt.size(); ++i)
    salt[i] = static_cast<std::uint8_t>(i + 1U);
  return true;
}
bool failingSalt(std::array<std::uint8_t, 16U>& salt) noexcept {
  salt.fill(9U);
  return false;
}
bool zeroSalt(std::array<std::uint8_t, 16U>& salt) noexcept {
  salt.fill(0U);
  return true;
}
// Independently generated HMAC-SHA256 vector for the exact canonical
// transcript and synthetic key 0x07 repeated 32 times.
void testOwnerProof(LocalSessionCrypto& crypto) {
  namespace out = growbox::app::output;
  LocalSessionOwner<LocalSessionCrypto> session(crypto);
  LocalSessionToken secret{};
  LoginObservation now{10U, 7U};
  const auto read = [&]() { return now; };
  assert(session.loginForProof("fixture-only-password", read, secret));
  assert(!session.authorize(secret, read)); // never a reusable HTTP bearer
  out::OwnerOutputCommand command{};
  command.boot_id = 2U;
  command.configuration_generation = 3U;
  command.session_epoch = 1U;
  command.lifecycle_generation = 4U;
  command.expected_revision = 5U;
  command.deadline_ms = 1000U;
  command.endpoint = 9U;
  command.action = out::OwnerOutputAction::ManualOn;
  OwnerOutputProof proof{7U, 1U, {0x43U, 0xdfU, 0x3bU, 0x5fU, 0x2cU, 0x4eU, 0x9dU, 0x28U,
                                  0xacU, 0xceU, 0x66U, 0xbcU, 0x74U, 0xb2U, 0x74U, 0x0aU,
                                  0xe9U, 0x31U, 0x2dU, 0x8dU, 0x50U, 0x3aU, 0xfeU, 0x60U,
                                  0x36U, 0x6dU, 0x3bU, 0xcaU, 0xadU, 0xe9U, 0x65U, 0x2eU}};
  OwnerOutputProof second{7U, 2U, {0x8eU, 0x8fU, 0xc1U, 0x17U, 0x1eU, 0xa3U, 0x6dU, 0xa9U,
                                   0xd3U, 0xf5U, 0x77U, 0x0fU, 0x28U, 0xa7U, 0x35U, 0x10U,
                                   0x34U, 0xbeU, 0xb1U, 0xd4U, 0x60U, 0x42U, 0x16U, 0xbdU,
                                   0x9fU, 0xa4U, 0xa4U, 0x97U, 0x4cU, 0x89U, 0xbaU, 0xf9U}};
  SessionAdmissionMailbox sessions;
  OwnerOutputMailbox mailbox;
  const auto submit = [&](const auto& c, const auto& p) {
    return submitAuthenticatedOwnerOutput(session, sessions, mailbox, c, p, read);
  };
  auto altered = command;
  altered.action = out::OwnerOutputAction::ManualOff;
  assert(!submit(altered, proof));
  altered = command;
  ++altered.expected_revision;
  assert(!submit(altered, proof));
  auto wrong = proof;
  ++wrong.service;
  assert(!submit(command, wrong));
  wrong = proof;
  wrong.tag[0] ^= 1U;
  assert(!submit(command, wrong));
  assert(submit(command, proof));
  assert(!submit(command, proof));
  // A valid proof is consumed even when a previous command occupies mailbox.
  assert(!submit(command, second));
  assert(mailbox.cancelQueued());
  assert(!submit(command, second));
  assert(!submit(command, proof));
  now.now_ms = 1000U;
  assert(!submit(command, second));
  session.revoke();
  assert(!submit(command, second));
  crypto.clear(secret);

  now = {10U, 7U};
  LocalOwnerProofService service(
      fixtureEntropy,
      [](const void* ctx) noexcept { return *static_cast<const LoginObservation*>(ctx); }, &now);
  SessionAdmission grant{};
  std::uint64_t issued_at{};
  assert(service.issuePhysical(secret, grant, issued_at));
  assert(grant.epoch == 1U && grant.service == 7U && issued_at == 10U);
  assert(!service.issuePhysical(secret, grant, issued_at));
  OwnerOutputTranscript transcript{};
  assert(encodeOwnerOutputProof(command, proof, transcript));
  std::string wire(transcript.data(), transcript.size());
  wire.append(reinterpret_cast<const char*>(proof.tag.data()), proof.tag.size());
  out::OwnerOutputCommand decoded{};
  OwnerOutputProof decoded_proof{};
  assert(decodeOwnerOutputProof(wire, decoded, decoded_proof));
  assert(decoded.endpoint == command.endpoint && decoded.action == command.action &&
         decoded_proof.tag == proof.tag);
  assert(!decodeOwnerOutputProof(wire.substr(1U), decoded, decoded_proof));
  auto tampered = wire;
  tampered[0] ^= 1;
  assert(!service.submit(tampered, 7U));
  tampered = wire;
  tampered[tampered.size() - 1U] ^= 1;
  assert(!service.submit(tampered, 7U));
  assert(!service.submit(wire, 8U));
  assert(service.submit(wire, 7U));
  assert(!service.submit(wire, 7U));
  out::OwnerOutputResult result{};
  assert(service.collect(7U, result) == OwnerOutputCollect::Pending);
  service.abandon();
  assert(!service.submit(wire, 7U));
  service.revoke();
  assert(!service.submit(wire, 7U));
  service.clear(secret);
}

void testOwnerProfileProof() {
  LoginObservation now{10U, 7U};
  LocalOwnerProofService service(
      fixtureEntropy,
      [](const void* ctx) noexcept { return *static_cast<const LoginObservation*>(ctx); }, &now);
  std::array<char, growbox::app::climate_io::runtime::profile::kMaximumIpoProfileJsonBytes> body{};
  assert(service.bindProfileBuffer(body.data(), body.size()));
  LocalSessionToken key{}, tag{};
  SessionAdmission grant{};
  std::uint64_t issued{};
  assert(service.issuePhysical(key, grant, issued));
  const auto frame = [&](std::uint64_t counter, IpoAdminOperation op, std::string_view data) {
    std::string wire(kOwnerProfileDomain);
    const auto append = [&](std::uint64_t v, unsigned n) {
      for (unsigned i = 0; i < n; ++i)
        wire.push_back(static_cast<char>(v >> (8U * (n - 1U - i))));
    };
    append(grant.service, 8);
    append(grant.epoch, 8);
    append(counter, 8);
    append(now.now_ms + 990U, 8);
    append(0U, 4);
    append(0U, 4);
    append(static_cast<unsigned>(op), 1);
    wire.append(data);
    assert(mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key.data(), key.size(),
                           reinterpret_cast<const unsigned char*>(wire.data()), wire.size(),
                           tag.data()) == 0);
    wire.append(reinterpret_cast<const char*>(tag.data()), tag.size());
    return wire;
  };
  auto wire = frame(1U, IpoAdminOperation::Preview, "{fixture}");
  auto altered = wire;
  altered[kOwnerProfileHeader] ^= 1;
  assert(!service.submitProfile(altered, 7U));
  assert(!service.submitProfile(wire, 8U));
  assert(service.submitProfile(wire, 7U));
  assert(!service.submitProfile(wire, 7U));
  const auto competing = frame(2U, IpoAdminOperation::Quiesce, "");
  assert(!service.submitProfile(competing, 7U)); // cannot displace original queued body
  unsigned count = 0;
  auto handle = [&](const IpoAdminRequest& r) {
    ++count;
    assert(r.operation == IpoAdminOperation::Preview && r.body == "{fixture}");
    IpoAdminResponse response{};
    response.status = IpoAdminStatus::Handled;
    return response;
  };
  assert(service.profileWorkPending());
  assert(!service.serviceProfile(handle, false) && count == 0);
  assert(service.profileWorkPending());
  assert(service.serviceProfile(handle, true));
  assert(!service.serviceProfile(handle) && count == 1);
  IpoAdminResponse response{};
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Ready);
  assert(response.status == IpoAdminStatus::Handled);
  assert(!service.profileWorkPending());
  assert(!service.submitProfile(wire, 7U));
  auto second = frame(3U, IpoAdminOperation::Preview, "{fixture}");
  assert(service.submitProfile(second, 7U));
  assert(!service.serviceProfile(handle, false) && count == 1);
  service.abandonProfile(); // HTTP timeout/cancellation while still queued
  assert(!service.profileWorkPending());
  assert(!service.serviceProfile(handle, true) && count == 1);
  auto third = frame(4U, IpoAdminOperation::Preview, "{fixture}");
  assert(service.submitProfile(third, 7U));
  assert(!service.serviceProfile(handle, false));
  now.now_ms = 1000U; // original signed deadline expires while draining
  assert(service.serviceProfile(handle, true) && count == 1);
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Rejected);
  assert(!service.profileWorkPending());
  const auto pending_pause = frame(5U, IpoAdminOperation::Quiesce, "");
  assert(service.submitProfile(pending_pause, 7U));
  assert(service.profilePausePending());
  assert(!service.serviceProfile(handle, false, true));
  unsigned pauses = 0;
  auto pause_handler = [&](const IpoAdminRequest& r) {
    assert(r.operation == IpoAdminOperation::Quiesce);
    ++pauses;
    IpoAdminResponse result{};
    result.status = IpoAdminStatus::Handled;
    return result;
  };
  assert(service.serviceProfile(pause_handler, true, true) && pauses == 1);
  assert(!service.profilePausePending() && !service.profileWorkPending());
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Ready);
  auto abandoned = frame(6U, IpoAdminOperation::Quiesce, "");
  assert(service.submitProfile(abandoned, 7U));
  service.abandonProfile();
  assert(!service.profilePausePending());
  auto ordinary = frame(7U, IpoAdminOperation::Preview, "{fixture}");
  assert(service.submitProfile(ordinary, 7U));
  assert(!service.profilePausePending());
  assert(service.serviceProfile(handle, false, true) && count == 2);
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Ready);
  auto expired = frame(8U, IpoAdminOperation::Quiesce, "");
  assert(service.submitProfile(expired, 7U));
  now.now_ms += 990U;
  assert(service.serviceProfile(pause_handler, true, true) && pauses == 1);
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Rejected);
  auto fourth = frame(9U, IpoAdminOperation::Preview, "{fixture}");
  assert(service.submitProfile(fourth, 7U));
  assert(!service.serviceProfile(handle, false));
  now.admission = 8U;
  assert(service.serviceProfile(handle, true) && count == 2);
  assert(service.collectProfile(7U, response) == OwnerOutputCollect::Rejected);
  service.revoke();
  assert(!service.submitProfile(second, 7U));
  OwnerProfileProof decoded{};
  const auto pause = frame(3U, IpoAdminOperation::Quiesce, "");
  const auto resume = frame(4U, IpoAdminOperation::Resume, "");
  assert(decodeOwnerProfileProof(pause, decoded) &&
         decoded.request.operation == IpoAdminOperation::Quiesce);
  assert(decodeOwnerProfileProof(resume, decoded) &&
         decoded.request.operation == IpoAdminOperation::Resume);
  assert(!decodeOwnerProfileProof(frame(5U, IpoAdminOperation::Quiesce, "{}"), decoded));
  service.clear(key);
}

int main() {
  testOwnerProfileProof();
  // Public synthetic test vector, independently generated with Python hashlib.
  LocalPasswordRecord record{};
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.version = LocalPasswordRecord::kVersion;
  for (std::size_t i = 0; i < record.salt.size(); ++i)
    record.salt[i] = static_cast<std::uint8_t>(i + 1U);
  record.digest = {0xb5U, 0xd7U, 0x52U, 0xcfU, 0xbfU, 0x75U, 0x47U, 0x53U, 0xfaU, 0xb1U, 0x1cU,
                   0x3cU, 0x03U, 0x7fU, 0x5cU, 0xcbU, 0x88U, 0xafU, 0x96U, 0x2aU, 0x04U, 0xc9U,
                   0xdeU, 0xf9U, 0xe9U, 0x28U, 0xd8U, 0x25U, 0x7dU, 0x76U, 0x66U, 0x08U};
  LocalPasswordRecord enrolled{};
  assert(!enrollLocalPassword(enrolled, "short", fixtureSalt));
  assert(!enrollLocalPassword(enrolled, "fixture-only-password", nullptr));
  assert(!enrollLocalPassword(enrolled, "fixture-only-password", failingSalt));
  assert(!enrollLocalPassword(enrolled, "fixture-only-password", zeroSalt));
  assert(enrolled.version == 0U && enrolled.salt == LocalPasswordRecord{}.salt &&
         enrolled.digest == LocalPasswordRecord{}.digest);
  assert(enrollLocalPassword(enrolled, "fixture-only-password", fixtureSalt));
  assert(enrolled.version == record.version && enrolled.salt == record.salt &&
         enrolled.digest == record.digest);
  assert(!enrollLocalPassword(enrolled, "different-password", fixtureSalt));
  assert(enrolled.digest == record.digest);
  assert(verifyLocalPassword(record, "fixture-only-password"));
  assert(!verifyLocalPassword(record, "fixture-only-passworD"));
  assert(!verifyLocalPassword(record, "short"));
  assert(!verifyLocalPassword(record, std::string(65, 'x')));
  LocalSessionToken token{}, empty{}, issued{};
  LocalSessionCrypto missing(record, nullptr);
  LocalSessionCrypto failure(record, failingEntropy);
  LocalSessionCrypto crypto(record, fixtureEntropy);
  token.fill(1U);
  assert(!missing.generate(token) && token == empty);
  assert(!failure.generate(token) && token == empty);
  assert(crypto.generate(token) && token != empty);
  assert(crypto.equal(token, token) && !crypto.equal(token, empty));
  crypto.clear(token);
  assert(token == empty);
  testOwnerProof(crypto);
  LocalSessionOwner<LocalSessionCrypto> session(crypto);
  const auto read = []() { return LoginObservation{0U, 1U}; };
  assert(session.login("fixture-only-password", read, issued));
  assert(session.authorize(issued, read));
  assert(!session.authorize(empty, read));
  session.revoke();
  assert(!session.authorize(issued, read));
  crypto.clear(issued);
  record.salt[0] ^= 1U;
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.salt.fill(0U);
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.version = 2U;
  assert(!verifyLocalPassword(record, "fixture-only-password"));
}
