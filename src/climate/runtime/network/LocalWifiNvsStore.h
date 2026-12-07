#pragma once

#include "climate/runtime/network/LocalWifiProfile.h"

namespace growbox::app::climate_io::runtime {

// Indeterminate is a write outcome: a mutation was attempted but neither
// the candidate nor the previous durable record could be confirmed.
// Unavailable from save means no mutation attempted or verified old record.
enum class LocalWifiStoreResult { Ok, Missing, Invalid, Unavailable, Indeterminate };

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
