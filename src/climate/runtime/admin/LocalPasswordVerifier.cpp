#include "climate/runtime/admin/LocalPasswordVerifier.h"

#include <algorithm>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>

namespace growbox::app::climate_io::runtime::admin {

namespace {
template <typename Bytes> bool allZero(const Bytes& bytes) noexcept {
  return std::all_of(bytes.begin(), bytes.end(), [](auto byte) { return byte == 0U; });
}

bool validPassword(std::string_view password) noexcept {
  return password.size() >= LocalPasswordRecord::kMinPasswordBytes &&
         password.size() <= LocalPasswordRecord::kMaxPasswordBytes;
}

bool derive(const LocalPasswordRecord& record, std::string_view password,
            std::array<std::uint8_t, 32U>& digest) noexcept {
  return mbedtls_pkcs5_pbkdf2_hmac_ext(
             MBEDTLS_MD_SHA256, reinterpret_cast<const unsigned char*>(password.data()),
             password.size(), record.salt.data(), record.salt.size(),
             LocalPasswordRecord::kIterations, static_cast<std::uint32_t>(digest.size()),
             digest.data()) == 0;
}
} // namespace

bool enrollLocalPassword(LocalPasswordRecord& record, std::string_view password,
                         PasswordSaltEntropy entropy) noexcept {
  if (record.version != 0U || !allZero(record.salt) || !allZero(record.digest) ||
      !validPassword(password) || !entropy)
    return false;
  LocalPasswordRecord candidate{};
  const bool ok = entropy(candidate.salt) && !allZero(candidate.salt) &&
                  derive(candidate, password, candidate.digest) && !allZero(candidate.digest);
  if (ok) {
    candidate.version = LocalPasswordRecord::kVersion;
    record = candidate;
  }
  mbedtls_platform_zeroize(&candidate, sizeof(candidate));
  return ok;
}

bool verifyLocalPassword(const LocalPasswordRecord& record, std::string_view password) noexcept {
  if (record.version != LocalPasswordRecord::kVersion || !validPassword(password) ||
      allZero(record.salt) || allZero(record.digest))
    return false;

  std::array<std::uint8_t, 32U> candidate{};
  const bool matches = derive(record, password, candidate) &&
                       mbedtls_ct_memcmp(candidate.data(), record.digest.data(),
                                         candidate.size()) == 0;
  mbedtls_platform_zeroize(candidate.data(), candidate.size());
  return matches;
}

} // namespace growbox::app::climate_io::runtime::admin
