#include "climate/runtime/admin/LocalPasswordVerifier.h"
#include <cassert>
#include <string>
using namespace growbox::app::climate_io::runtime::admin;
int main() {
  // Public synthetic test vector, independently generated with Python hashlib.
  LocalPasswordRecord record{};
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.version = LocalPasswordRecord::kVersion;
  for (std::size_t i = 0; i < record.salt.size(); ++i)
    record.salt[i] = static_cast<std::uint8_t>(i + 1U);
  record.digest = {0xb5U, 0xd7U, 0x52U, 0xcfU, 0xbfU, 0x75U, 0x47U, 0x53U,
                   0xfaU, 0xb1U, 0x1cU, 0x3cU, 0x03U, 0x7fU, 0x5cU, 0xcbU,
                   0x88U, 0xafU, 0x96U, 0x2aU, 0x04U, 0xc9U, 0xdeU, 0xf9U,
                   0xe9U, 0x28U, 0xd8U, 0x25U, 0x7dU, 0x76U, 0x66U, 0x08U};
  assert(verifyLocalPassword(record, "fixture-only-password"));
  assert(!verifyLocalPassword(record, "fixture-only-passworD"));
  assert(!verifyLocalPassword(record, "short"));
  assert(!verifyLocalPassword(record, std::string(65, 'x')));
  record.salt[0] ^= 1U;
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.salt.fill(0U);
  assert(!verifyLocalPassword(record, "fixture-only-password"));
  record.version = 2U;
  assert(!verifyLocalPassword(record, "fixture-only-password"));
}
