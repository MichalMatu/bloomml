#pragma once

#include "climate/runtime/network/LocalWifiNvsStore.h"

namespace growbox::app::climate_io::runtime {

// Wi-Fi owner policy, not storage or radio authority. Unknown durable state
// is not rollback evidence; stop the service rather than claim a saved profile.
enum class LocalWifiPersistenceDecision { Saved, Reject, Hold };

constexpr LocalWifiPersistenceDecision
localWifiPersistenceDecision(LocalWifiStoreResult result) noexcept {
  if (result == LocalWifiStoreResult::Ok)
    return LocalWifiPersistenceDecision::Saved;
  if (result == LocalWifiStoreResult::Indeterminate)
    return LocalWifiPersistenceDecision::Hold;
  return LocalWifiPersistenceDecision::Reject;
}

} // namespace growbox::app::climate_io::runtime
