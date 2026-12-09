#pragma once

#include "climate/input/ble/BleDiscoveryRegistry.h"
#include "climate/runtime/admin/StatusJsonWriter.h"

#include <algorithm>

namespace growbox::app::climate_io::runtime::admin {

inline const char* discoveryKind(native::DiscoveredClimateKind kind) noexcept {
  switch (kind) {
  case native::DiscoveredClimateKind::Tp357:
    return "tp357";
  case native::DiscoveredClimateKind::Tp357s:
    return "tp357s";
  case native::DiscoveredClimateKind::BthomeV2:
    return "bthome_v2";
  }
  return nullptr;
}

inline void discoveryMac(StatusJsonWriter& w, const std::array<std::uint8_t, 6>& mac) noexcept {
  // Fixed hex bytes only, no untrusted device names or arbitrary strings.
  char text[20]{};
  const int count = std::snprintf(text, sizeof(text), "\"%02X:%02X:%02X:%02X:%02X:%02X\"",
                                  static_cast<unsigned>(mac[0]), static_cast<unsigned>(mac[1]),
                                  static_cast<unsigned>(mac[2]), static_cast<unsigned>(mac[3]),
                                  static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));
  if (count != 19)
    w.reject();
  else
    w.raw(text);
}

inline void writeDiscoveryDevice(StatusJsonWriter& w, const native::BleDiscoveredClimate& e,
                                 std::uint64_t now) noexcept {
  if (e.first_seen_ms > e.last_seen_ms || e.last_seen_ms > now ||
      (e.accepted && (e.last_valid_ms < e.first_seen_ms || e.last_valid_ms > e.last_seen_ms))) {
    w.reject();
    return;
  }
  const bool valid = e.accepted != 0U;
  w.raw("{");
  w.key("mac");
  discoveryMac(w, e.mac);
  w.raw(",");
  w.key("address_type");
  w.integer(e.address_type);
  w.raw(",");
  w.key("kind");
  w.token(discoveryKind(e.kind));
  w.raw(",");
  w.key("packets");
  w.integer(e.packets);
  w.raw(",");
  w.key("accepted");
  w.integer(e.accepted);
  w.raw(",");
  w.key("rejected");
  w.integer(e.rejected);
  if (e.kind == native::DiscoveredClimateKind::BthomeV2) {
    constexpr const char* names[] = {
        "no_service_data",  "too_short",          "unsupported_version",        "encrypted",
        "truncated_object", "unsupported_object", "missing_climate_measurement"};
    static_assert(sizeof(names) / sizeof(names[0]) ==
                  static_cast<std::size_t>(native::BthomeRejectReason::Count));
    w.raw(",");
    w.key("bthome_reject_reasons");
    w.raw("{");
    for (std::size_t i = 0; i < e.bthome_reject_reasons.size(); ++i) {
      if (i)
        w.raw(",");
      w.key(names[i]);
      w.integer(e.bthome_reject_reasons[i]);
    }
    w.raw("}");
  }
  w.raw(",");
  w.key("observed_ms");
  w.integer(now - e.first_seen_ms);
  w.raw(",");
  w.key("last_seen_age_ms");
  w.integer(now - e.last_seen_ms);
  w.raw(",");
  w.key("last_valid_age_ms");
  valid ? w.integer(now - e.last_valid_ms) : w.null();
  w.raw(",");
  w.key("max_valid_gap_ms");
  valid ? w.integer(std::max(e.max_valid_gap_ms, now - e.last_valid_ms)) : w.null();
  w.raw(",");
  w.key("rssi_dbm");
  e.last_rssi == 127 ? w.null() : w.number(e.last_rssi);
  w.raw(",");
  w.key("min_rssi_dbm");
  e.min_rssi == 127 ? w.null() : w.number(e.min_rssi);
  w.raw(",");
  w.key("max_rssi_dbm");
  e.max_rssi == 127 ? w.null() : w.number(e.max_rssi);
  w.raw(",");
  w.key("temperature_c");
  valid ? w.number(e.temperature_c) : w.null();
  w.raw(",");
  w.key("humidity_pct");
  valid ? w.number(e.humidity_pct) : w.null();
  w.raw(",");
  w.key("reported_battery_pct");
  valid&& e.has_battery ? w.integer(e.battery_pct) : w.null();
  w.raw("}");
}

inline std::size_t encodeBleDiscovery(const native::BleDiscoverySnapshot& view, bool scanning,
                                      char* buffer, std::size_t capacity) noexcept {
  StatusJsonWriter w(buffer, capacity);
  if (view.count > view.devices.size()) {
    w.reject();
    return 0U;
  }
  w.raw("{");
  w.key("schema_version");
  w.integer(1U);
  w.raw(",");
  w.key("captured_ms");
  w.integer(view.captured_ms);
  w.raw(",");
  w.key("scanning");
  w.boolean(scanning);
  w.raw(",");
  w.key("capacity");
  w.integer(view.devices.size());
  w.raw(",");
  w.key("capacity_drops");
  w.integer(view.capacity_drops);
  w.raw(",");
  w.key("lock_drops");
  w.integer(view.lock_drops);
  w.raw(",");
  w.key("scanner");
  w.raw("{");
  w.key("scan_starts");
  w.integer(view.scan_starts);
  w.raw(",");
  w.key("scan_errors");
  w.integer(view.scan_errors);
  w.raw(",");
  w.key("scan_restarts");
  w.integer(view.scan_restarts);
  w.raw(",");
  w.key("scan_completes");
  w.integer(view.scan_completes);
  w.raw(",");
  w.key("adv_lock_drops");
  w.integer(view.adv_lock_drops);
  w.raw(",");
  w.key("advertisements");
  w.integer(view.advertisements);
  w.raw(",");
  w.key("non_target_advertisements");
  w.integer(view.non_target_advertisements);
  w.raw("},");
  w.key("devices");
  w.raw("[");
  for (std::size_t i = 0; i < view.count; ++i) {
    if (i)
      w.raw(",");
    writeDiscoveryDevice(w, view.devices[i], view.captured_ms);
  }
  w.raw("]}");
  return w.size();
}
} // namespace growbox::app::climate_io::runtime::admin
