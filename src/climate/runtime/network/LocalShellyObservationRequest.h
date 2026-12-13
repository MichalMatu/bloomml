#pragma once
#include "climate/runtime/network/ShellyReadOnlyHttp.h"
#include <string_view>

namespace growbox::app::climate_io::runtime {

// Physical service UART only. Fixed-size hex records: IPv4 (4 bytes),
// MAC (6), generation (1), component (1). Always meter-only.
inline bool decodeLocalShellyObservationRequest(std::string_view line,
                                                ShellyReadOnlyTargets& targets) noexcept {
  targets = {};
  constexpr std::string_view prefix = "shelly observe ";
  if (line.substr(0U, prefix.size()) != prefix)
    return false;
  line.remove_prefix(prefix.size());
  if (line == "clear")
    return true;
  constexpr std::size_t kRecord = 24U;
  if (line.empty() || line.size() % kRecord || line.size() / kRecord > targets.kCapacity)
    return false;
  const auto hex = [](char c) noexcept -> int {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  };
  ShellyReadOnlyTargets candidate{};
  candidate.count = line.size() / kRecord;
  for (std::size_t i = 0U; i < candidate.count; ++i) {
    std::array<std::uint8_t, 12U> bytes{};
    for (std::size_t j = 0U; j < bytes.size(); ++j) {
      const auto hi = hex(line[i * kRecord + j * 2U]);
      const auto lo = hex(line[i * kRecord + j * 2U + 1U]);
      if (hi < 0 || lo < 0)
        return false;
      bytes[j] = static_cast<std::uint8_t>(hi * 16 + lo);
    }
    auto& location = candidate.locations[i];
    for (std::size_t j = 0U; j < 4U; ++j)
      location.ipv4[j] = bytes[j];
    for (std::size_t j = 0U; j < 6U; ++j)
      location.channel.mac[j] = bytes[4U + j];
    location.channel.generation = bytes[10U];
    location.channel.component = bytes[11U];
    location.channel.actuator = false;
  }
  if (!candidate.valid())
    return false;
  targets = candidate;
  return true;
}

} // namespace growbox::app::climate_io::runtime
