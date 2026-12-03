#pragma once

#include "climate/runtime/network/RuntimeWifiConfig.h"

namespace growbox::app::climate_io::runtime {

// The future private USB ingress may use this fixed-format RAM-only frame.
// This is not a console command and must not be passed through echoed input,
// shell arguments, telemetry, crash capture or persistent storage.
inline void clearRuntimeWifiConfig(RuntimeWifiConfig& config) noexcept {
  auto* bytes = reinterpret_cast<volatile unsigned char*>(&config);
  for (std::size_t i = 0; i < sizeof(config); ++i)
    bytes[i] = 0U;
}

inline int provisioningHex(char c) noexcept {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

// Exact frame: hex(ssid) SP hex(passphrase). The caller owns a dedicated
// no-echo buffer and must wipe it on every exit. No trailing newline here.
// This decoder never reports raw input and clears output on all failures.
inline bool decodeRuntimeWifiProvisioning(const char* frame, std::size_t size,
                                          RuntimeWifiConfig& config) noexcept {
  clearRuntimeWifiConfig(config);
  constexpr std::size_t max_size = 2U * 32U + 1U + 2U * 63U;
  if (!frame || size > max_size || size < 19U)
    return false;
  std::size_t split = 0U;
  while (split < size && frame[split] != ' ')
    ++split;
  if (split == size || split == 0U || split % 2U || split > 64U)
    return false;
  const auto remaining = size - split - 1U;
  if (remaining < 16U || remaining > 126U || remaining % 2U)
    return false;
  const auto decode = [](const char* input, std::size_t length, auto& output) {
    for (std::size_t i = 0; i < length / 2U; ++i) {
      const int high = provisioningHex(input[i * 2U]);
      const int low = provisioningHex(input[i * 2U + 1U]);
      if (high < 0 || low < 0)
        return false;
      output[i] = static_cast<std::uint8_t>(high * 16 + low);
    }
    return true;
  };
  config.ssid_length = split / 2U;
  config.password_length = remaining / 2U;
  if (!decode(frame, split, config.ssid) ||
      !decode(frame + split + 1U, remaining, config.password) || !validRuntimeWifiConfig(config)) {
    clearRuntimeWifiConfig(config);
    return false;
  }
  return true;
}

} // namespace growbox::app::climate_io::runtime
