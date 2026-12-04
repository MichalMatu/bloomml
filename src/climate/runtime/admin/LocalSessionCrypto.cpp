#include "climate/runtime/admin/LocalSessionCrypto.h"

extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/platform_util.h>

namespace growbox::app::climate_io::runtime::admin {

bool LocalSessionCrypto::verify(std::string_view password) const noexcept {
  return verifyLocalPassword(record_, password);
}

bool LocalSessionCrypto::generate(LocalSessionToken& token) const noexcept {
  clear(token);
  if (entropy_ == nullptr || !entropy_(token) ||
      std::all_of(token.begin(), token.end(), [](auto byte) { return byte == 0U; })) {
    clear(token);
    return false;
  }
  return true;
}

bool LocalSessionCrypto::equal(const LocalSessionToken& a,
                               const LocalSessionToken& b) const noexcept {
  return mbedtls_ct_memcmp(a.data(), b.data(), a.size()) == 0;
}

void LocalSessionCrypto::clear(LocalSessionToken& token) const noexcept {
  mbedtls_platform_zeroize(token.data(), token.size());
}

} // namespace growbox::app::climate_io::runtime::admin
