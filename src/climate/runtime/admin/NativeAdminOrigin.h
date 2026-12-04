#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

// Canonical HTTPS IPv4 origin for the isolated private-network MVP.
// No alternate host spellings, userinfo, explicit port or trailing path.
inline bool parseNativeAdminOrigin(std::string_view origin,
                                   std::array<std::uint8_t, 4U>& ip) noexcept {
  ip = {};
  constexpr std::string_view prefix = "https://";
  if (origin.substr(0U, prefix.size()) != prefix)
    return false;
  origin.remove_prefix(prefix.size());
  std::array<std::uint8_t, 4U> candidate{};
  for (std::size_t i = 0U; i < candidate.size(); ++i) {
    const auto dot = origin.find('.');
    if ((i != 3U && dot == std::string_view::npos) ||
        (i == 3U && dot != std::string_view::npos))
      return false;
    const auto part = origin.substr(0U, dot);
    if (part.empty() || part.size() > 3U || (part.size() > 1U && part[0] == '0'))
      return false;
    unsigned value = 0U;
    for (char c : part) {
      if (c < '0' || c > '9')
        return false;
      value = value * 10U + static_cast<unsigned>(c - '0');
    }
    if (value > 255U)
      return false;
    candidate[i] = static_cast<std::uint8_t>(value);
    if (i != 3U)
      origin.remove_prefix(dot + 1U);
  }
  if (!(candidate[0] == 10U ||
        (candidate[0] == 172U && candidate[1] >= 16U && candidate[1] <= 31U) ||
        (candidate[0] == 192U && candidate[1] == 168U)) ||
      candidate[3] == 0U || candidate[3] == 255U)
    return false;
  ip = candidate;
  return true;
}

} // namespace growbox::app::climate_io::runtime::admin
