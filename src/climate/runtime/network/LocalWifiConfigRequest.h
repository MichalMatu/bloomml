#pragma once

#include "climate/runtime/network/LocalWifiProfile.h"
#include "climate/runtime/network/RuntimeWifiProvisioning.h"
#include <string_view>

namespace growbox::app::climate_io::runtime {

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
