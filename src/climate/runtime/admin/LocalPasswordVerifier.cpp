#include "climate/runtime/admin/LocalPasswordVerifier.h"

#include <algorithm>
#include <mbedtls/constant_time.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>

namespace growbox::app::climate_io::runtime::admin {

bool verifyLocalPassword(const LocalPasswordRecord& record,
                         std::string_view password) noexcept {
  if (record.version != LocalPasswordRecord::kVersion ||
      password.size() < LocalPasswordRecord::kMinPasswordBytes ||
      password.size() > LocalPasswordRecord::kMaxPasswordBytes ||
      std::all_of(record.salt.begin(), record.salt.end(), [](auto byte) { return byte == 0U; }) ||
      std::all_of(record.digest.begin(), record.digest.end(), [](auto byte) { return byte == 0U; }))
    return false;

  std::array<std::uint8_t, 32U> candidate{};
  const auto status = mbedtls_pkcs5_pbkdf2_hmac_ext(
      MBEDTLS_MD_SHA256, reinterpret_cast<const unsigned char*>(password.data()), password.size(),
      record.salt.data(), record.salt.size(), LocalPasswordRecord::kIterations,
      static_cast<std::uint32_t>(candidate.size()), candidate.data());
  const bool matches = status == 0 &&
                       mbedtls_ct_memcmp(candidate.data(), record.digest.data(), candidate.size()) ==
                           0;
  mbedtls_platform_zeroize(candidate.data(), candidate.size());
  return matches;
}

} // namespace growbox::app::climate_io::runtime::admin
