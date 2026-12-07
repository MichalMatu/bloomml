#pragma once

#include "climate/runtime/network/LocalWifiProfile.h"

namespace growbox::app::climate_io::runtime {

enum class LocalWifiStoreResult { Ok, Missing, Invalid, Unavailable };

// The Wi-Fi owner alone uses this store. Separate from IPO/output NVS.
// One canonical versioned blob per record, no secret logs, no erase-on-error.
class LocalWifiNvsStore final {
public:
  LocalWifiStoreResult loadInternetTime(bool& enabled) noexcept;
  LocalWifiStoreResult saveInternetTime(bool enabled) noexcept;
  LocalWifiStoreResult loadProfile(LocalWifiProfile& output) noexcept;
  LocalWifiStoreResult loadSetupAp(RuntimeWifiConfig& output) noexcept;
  LocalWifiStoreResult saveProfile(const LocalWifiProfile& confirmed) noexcept;
  LocalWifiStoreResult saveSetupAp(const RuntimeWifiConfig& config) noexcept;
};

} // namespace growbox::app::climate_io::runtime
