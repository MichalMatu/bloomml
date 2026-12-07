#pragma once

#include "climate/runtime/network/LocalWifiProfile.h"
#include "climate/runtime/network/RuntimeWifiProvisioning.h"
#include <string_view>

namespace growbox::app::climate_io::runtime {

// AP security changes have their own bounded request, independent of STA settings.
inline bool decodeLocalApPassword(std::string_view body, RuntimeWifiConfig& output) noexcept {
  clearRuntimeWifiConfig(output);
  if (body == "ap_password")
    return true;
  constexpr std::string_view prefix = "ap_password ";
  if (body.substr(0, prefix.size()) != prefix)
    return false;
  const auto password = body.substr(prefix.size());
  if (password.size() < 8U || password.size() > 63U)
    return false;
  for (const auto c : password)
    if (c < 32 || c > 126)
      return false;
  output.password_length = password.size();
  for (std::size_t i = 0; i < password.size(); ++i)
    output.password[i] = static_cast<std::uint8_t>(password[i]);
  return true;
}

// Independent exact setting; never interprets arbitrary text as enabled.
inline bool decodeInternetTimeRequest(std::string_view body, bool& enabled) noexcept {
  enabled = false;
  if (body == "internet_time off")
    return true;
  if (body != "internet_time on")
    return false;
  enabled = true;
  return true;
}

// Local physical service console only; explicit known locked outputs required.
// Reuse the exact HTTP setting decoder, not a separate persistence mechanism.
inline bool decodeServiceInternetTimeRequest(std::string_view line, const bool* outputs_active,
                                             bool& enabled) noexcept {
  enabled = false;
  constexpr std::string_view prefix = "wifi ";
  return outputs_active != nullptr && !*outputs_active && line.substr(0, prefix.size()) == prefix &&
         decodeInternetTimeRequest(line.substr(prefix.size()), enabled);
}

// Small canonical body, not a URL/query string. No allocation, no logging.
// AP or STA/APSTA plus the existing bounded private credential encoding.
inline bool decodeLocalWifiRequest(std::string_view body, LocalWifiProfile& output) noexcept {
  clearRuntimeWifiConfig(output.station);
  output.mode = LocalWifiMode::Ap;
  if (body == "ap")
    return true;
  LocalWifiMode mode{};
  std::size_t prefix{};
  if (body.substr(0, 4U) == "sta ") {
    mode = LocalWifiMode::Sta;
    prefix = 4U;
  } else if (body.substr(0, 7U) == "ap_sta ") {
    mode = LocalWifiMode::ApSta;
    prefix = 7U;
  } else {
    return false;
  }
  if (!decodeRuntimeWifiProvisioning(body.data() + prefix, body.size() - prefix, output.station))
    return false;
  output.mode = mode;
  return true;
}

} // namespace growbox::app::climate_io::runtime
