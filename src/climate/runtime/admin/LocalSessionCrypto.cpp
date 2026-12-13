#include "climate/runtime/admin/LocalSessionCrypto.h"

extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/md.h>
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

bool LocalSessionCrypto::verifyProof(const LocalSessionToken& key, std::string_view canonical,
                                     const LocalSessionToken& tag) const noexcept {
  if (canonical.empty() || canonical.size() > 32768U ||
      std::all_of(key.begin(), key.end(), [](auto byte) { return byte == 0U; }))
    return false;
  LocalSessionToken computed{};
  const auto* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  const bool matches = md &&
                       mbedtls_md_hmac(md, key.data(), key.size(),
                                       reinterpret_cast<const unsigned char*>(canonical.data()),
                                       canonical.size(), computed.data()) == 0 &&
                       equal(computed, tag);
  clear(computed);
  return matches;
}

void LocalSessionCrypto::clear(LocalSessionToken& token) const noexcept {
  mbedtls_platform_zeroize(token.data(), token.size());
}

} // namespace growbox::app::climate_io::runtime::admin
