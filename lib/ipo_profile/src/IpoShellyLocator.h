#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace growbox::ipo {

// Network location only, never device identity or an admission credential.
// The RFC1918 address ranges plus channel 0..3 fit injectively into uint32_t.
struct ShellyLocator {
  std::array<std::uint8_t, 4U> ipv4{};
  std::uint8_t component{};
};

inline std::uint32_t encodeShellyLocator(const ShellyLocator& value) noexcept {
  const auto& ip = value.ipv4;
  if (value.component > 3U || ip[3] == 0U || ip[3] == 255U)
    return 0U;
  std::uint32_t tag{}, host{};
  if (ip[0] == 10U) {
    tag = 1U;
    host = (std::uint32_t(ip[1]) << 16U) | (std::uint32_t(ip[2]) << 8U) | ip[3];
  } else if (ip[0] == 172U && ip[1] >= 16U && ip[1] <= 31U) {
    tag = 2U;
    host = (std::uint32_t(ip[1] - 16U) << 16U) | (std::uint32_t(ip[2]) << 8U) | ip[3];
  } else if (ip[0] == 192U && ip[1] == 168U) {
    tag = 3U;
    host = (std::uint32_t(ip[2]) << 8U) | ip[3];
  } else {
    return 0U;
  }
  return (tag << 30U) | (host << 2U) | value.component;
}

inline bool decodeShellyLocator(std::uint32_t encoded, ShellyLocator& value) noexcept {
  value = {};
  const auto tag = encoded >> 30U;
  const auto host = (encoded & 0x3FFFFFFFU) >> 2U;
  ShellyLocator candidate{};
  candidate.component = static_cast<std::uint8_t>(encoded & 3U);
  const auto b = static_cast<std::uint8_t>((host >> 16U) & 255U);
  const auto c = static_cast<std::uint8_t>((host >> 8U) & 255U);
  const auto d = static_cast<std::uint8_t>(host & 255U);
  if (tag == 1U && host <= 0xFFFFFFU)
    candidate.ipv4 = {10U, b, c, d};
  else if (tag == 2U && host <= 0xFFFFFU)
    candidate.ipv4 = {172U, static_cast<std::uint8_t>(16U + b), c, d};
  else if (tag == 3U && host <= 0xFFFFU)
    candidate.ipv4 = {192U, 168U, c, d};
  else
    return false;
  if (encodeShellyLocator(candidate) != encoded)
    return false;
  value = candidate;
  return true;
}

inline bool parseShellyLocator(std::string_view text, std::uint32_t& encoded) noexcept {
  encoded = 0U;
  constexpr std::string_view prefix = "shelly:";
  if (text.substr(0U, prefix.size()) != prefix)
    return false;
  text.remove_prefix(prefix.size());
  ShellyLocator locator{};
  for (std::size_t i = 0U; i < locator.ipv4.size(); ++i) {
    const auto end = text.find(i == 3U ? ':' : '.');
    if (end == std::string_view::npos || end == 0U || end > 3U ||
        (end > 1U && text.front() == '0'))
      return false;
    unsigned n = 0U;
    for (char digit : text.substr(0U, end)) {
      if (digit < '0' || digit > '9')
        return false;
      n = n * 10U + unsigned(digit - '0');
    }
    if (n > 255U)
      return false;
    locator.ipv4[i] = static_cast<std::uint8_t>(n);
    text.remove_prefix(end + 1U);
  }
  if (text.size() != 1U || text.front() < '0' || text.front() > '3')
    return false;
  locator.component = static_cast<std::uint8_t>(text.front() - '0');
  encoded = encodeShellyLocator(locator);
  return encoded != 0U;
}

} // namespace growbox::ipo
