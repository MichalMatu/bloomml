#pragma once
#include <cstdint>
#include <string_view>

namespace growbox::ipo {

// Portable configuration value, not a radio driver or actuation authority.
struct Rf433Address {
  std::uint32_t on{}, off{};
  std::uint8_t protocol{}, bits{};
  std::uint16_t pulse_us{};
  std::uint8_t repeat{};
  constexpr bool operator==(const Rf433Address& b) const noexcept {
    return on == b.on && off == b.off && protocol == b.protocol && bits == b.bits &&
           pulse_us == b.pulse_us && repeat == b.repeat;
  }
};
constexpr bool validRf433Address(const Rf433Address& a) noexcept {
  return a.on && a.off && a.on != a.off && a.protocol >= 1U && a.protocol <= 12U &&
         a.bits >= 1U && a.bits <= 32U && a.pulse_us >= 40U && a.pulse_us <= 2000U &&
         a.repeat >= 1U && a.repeat <= 50U &&
         (a.bits == 32U || ((a.on >> a.bits) == 0U && (a.off >> a.bits) == 0U));
}
constexpr bool customRf433Locator(std::uint32_t value) noexcept {
  return (value & 0x80000000U) != 0U;
}
// Driver-scoped stable locator. The complete payload is authoritative;
// fingerprint collisions are rejected, never used to merge devices.
constexpr std::uint32_t rf433Locator(const Rf433Address& a) noexcept {
  std::uint32_t hash = 2166136261U;
  const std::uint32_t values[]{a.on, a.off, a.protocol, a.bits, a.pulse_us, a.repeat};
  for (auto v : values)
    for (unsigned i = 0U; i < 4U; ++i) {
      hash = (hash ^ ((v >> (8U * i)) & 255U)) * 16777619U;
    }
  return hash | 0x80000000U;
}
constexpr bool rf433Overlap(const Rf433Address& a, const Rf433Address& b) noexcept {
  return a.protocol == b.protocol && a.bits == b.bits &&
         (a.on == b.on || a.on == b.off || a.off == b.on || a.off == b.off);
}
inline bool parseRf433Address(std::string_view text, Rf433Address& out) noexcept {
  out = {};
  constexpr std::string_view prefix = "rf433:";
  if (text.substr(0, prefix.size()) != prefix)
    return false;
  text.remove_prefix(prefix.size());
  std::uint32_t values[6]{};
  for (unsigned i = 0; i < 6U; ++i) {
    const auto at = text.find(':');
    if ((i == 5U) != (at == std::string_view::npos))
      return false;
    const auto part = text.substr(0, at);
    if (part.empty() || part.size() > 10U || (part.size() > 1U && part.front() == '0'))
      return false;
    std::uint64_t n = 0;
    for (char c : part) {
      if (c < '0' || c > '9')
        return false;
      n = n * 10U + static_cast<unsigned>(c - '0');
      if (n > UINT32_MAX)
        return false;
    }
    values[i] = static_cast<std::uint32_t>(n);
    if (i != 5U)
      text.remove_prefix(at + 1U);
  }
  if (values[2] > 12U || values[3] > 32U || values[4] > 2000U || values[5] > 50U)
    return false;
  const Rf433Address a{values[0], values[1], static_cast<std::uint8_t>(values[2]),
                       static_cast<std::uint8_t>(values[3]), static_cast<std::uint16_t>(values[4]),
                       static_cast<std::uint8_t>(values[5])};
  if (!validRf433Address(a))
    return false;
  out = a;
  return true;
}
} // namespace growbox::ipo
