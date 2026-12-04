#include "climate/runtime/admin/LocalSessionCrypto.h"
#include <cassert>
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
int main() {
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
