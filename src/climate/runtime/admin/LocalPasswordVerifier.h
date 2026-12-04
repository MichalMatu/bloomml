#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

// Version 1 is PBKDF2-HMAC-SHA256 with a unique random 128-bit salt.
// A default-constructed record is deliberately not enrolled.
// Persistence, enrollment and secure random generation belong to the
// commissioning owner, not to the verifier.
struct LocalPasswordRecord {
  static constexpr std::uint8_t kVersion = 1U;
  static constexpr unsigned int kIterations = 600000U;
  static constexpr std::size_t kMinPasswordBytes = 16U;
  static constexpr std::size_t kMaxPasswordBytes = 64U;

  std::uint8_t version = 0U;
  std::array<std::uint8_t, 16U> salt{};
  std::array<std::uint8_t, 32U> digest{};
};

using PasswordSaltEntropy = bool (*)(std::array<std::uint8_t, 16U>&) noexcept;

// One-time, volatile enrollment by the dedicated local commissioning owner.
// Caller supplies qualified entropy and clears its password input. Never
// replace an enrolled record or run this in the control loop.
bool enrollLocalPassword(LocalPasswordRecord& record, std::string_view password,
                         PasswordSaltEntropy entropy) noexcept;

// Run only in the dedicated, rate-limited login owner, never the control
// loop. Input storage remains caller-owned and must be cleared there.
// False includes unenrolled, malformed, incorrect and SDK failure.
bool verifyLocalPassword(const LocalPasswordRecord& record, std::string_view password) noexcept;

} // namespace growbox::app::climate_io::runtime::admin
