#include "climate/input/ble/BleDiscoveryRegistry.h"

#include "climate/input/ble/BthomeV2Decoder.h"
#include "climate/input/ble/Tp357Decoder.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace growbox::app::climate_io::native {
namespace {
void increment(std::uint32_t& value) noexcept {
  if (value != std::numeric_limits<std::uint32_t>::max())
    ++value;
}

// Only explicitly identified TP357/TP357S or BTHome climate advertisements.
// Arbitrary manufacturer payloads must not be interpreted as TP357 sensors.
bool tp357Name(const std::uint8_t* data, std::size_t size, DiscoveredClimateKind& kind) noexcept {
  for (std::size_t i = 0; i < size;) {
    const std::size_t length = data[i];
    if (length == 0U || length >= size - i)
      break;
    if (data[i + 1U] == 0x08U || data[i + 1U] == 0x09U) {
      const auto* name = data + i + 2U;
      const auto n = length - 1U;
      if (n >= 5U && std::memcmp(name, "TP357", 5U) == 0) {
        const bool s = n >= 6U && name[5] == 'S';
        const auto prefix = s ? 6U : 5U;
        if (n == prefix || (n == prefix + 7U && name[prefix] == ' ' && name[prefix + 1U] == '(' &&
                            name[n - 1U] == ')')) {
          kind = s ? DiscoveredClimateKind::Tp357s : DiscoveredClimateKind::Tp357;
          return true;
        }
      }
    }
    i += length + 1U;
  }
  return false;
}

struct DecodedClimate {
  float temperature = 0.0F;
  float humidity = 0.0F;
  bool has_battery = false;
  std::uint8_t battery = 0U;
  BthomeRejectReason reason = BthomeRejectReason::MissingClimateMeasurement;
};

bool decode(DiscoveredClimateKind kind, const std::uint8_t* data, std::size_t size,
            DecodedClimate& result) noexcept {
  if (kind != DiscoveredClimateKind::BthomeV2) {
    Tp357Measurement value{};
    if (decodeTp357Advertisement(data, size, value) != Tp357DecodeStatus::Ok)
      return false;
    result = {value.temperature_c, value.relative_humidity_pct, value.has_battery,
              value.battery_pct};
    return true;
  }
  const std::uint8_t* payload = nullptr;
  std::size_t length = 0U;
  BthomeV2Measurement value{};
  if (!findBthomeV2ServiceData(data, size, payload, length)) {
    result.reason = BthomeRejectReason::NoServiceData;
    return false;
  }
  switch (decodeBthomeV2(payload, length, value)) {
  case BthomeV2DecodeStatus::Ok:
    break;
  case BthomeV2DecodeStatus::TooShort:
    result.reason = BthomeRejectReason::TooShort;
    return false;
  case BthomeV2DecodeStatus::UnsupportedVersion:
    result.reason = BthomeRejectReason::UnsupportedVersion;
    return false;
  case BthomeV2DecodeStatus::Encrypted:
    result.reason = BthomeRejectReason::Encrypted;
    return false;
  case BthomeV2DecodeStatus::TruncatedObject:
    result.reason = BthomeRejectReason::TruncatedObject;
    return false;
  case BthomeV2DecodeStatus::UnsupportedObject:
    result.reason = BthomeRejectReason::UnsupportedObject;
    return false;
  case BthomeV2DecodeStatus::MissingClimateMeasurement:
    result.reason = BthomeRejectReason::MissingClimateMeasurement;
    return false;
  }
  if (!value.has_temperature || !value.has_humidity)
    return false;
  result = {value.temperature_c, value.relative_humidity_pct, value.has_battery, value.battery_pct};
  return true;
}

void record(BleDiscoveredClimate& entry, const DecodedClimate& value, bool valid, std::int8_t rssi,
            std::uint64_t now_ms) noexcept {
  if (now_ms < entry.last_seen_ms)
    return;
  increment(entry.packets);
  entry.last_seen_ms = now_ms;
  if (rssi >= -127 && rssi <= 0) {
    if (entry.last_rssi == 127) {
      entry.min_rssi = rssi;
      entry.max_rssi = rssi;
    } else {
      entry.min_rssi = std::min(entry.min_rssi, rssi);
      entry.max_rssi = std::max(entry.max_rssi, rssi);
    }
    entry.last_rssi = rssi;
  }
  if (!valid) {
    increment(entry.rejected);
    if (entry.kind == DiscoveredClimateKind::BthomeV2)
      increment(entry.bthome_reject_reasons[static_cast<std::size_t>(value.reason)]);
    return;
  }
  if (entry.accepted != 0U)
    entry.max_valid_gap_ms = std::max(entry.max_valid_gap_ms, now_ms - entry.last_valid_ms);
  else
    entry.max_valid_gap_ms = now_ms - entry.first_seen_ms;
  increment(entry.accepted);
  entry.last_valid_ms = now_ms;
  entry.temperature_c = value.temperature;
  entry.humidity_pct = value.humidity;
  entry.has_battery = value.has_battery;
  entry.battery_pct = value.battery;
}
} // namespace

void BleDiscoveryRegistry::observe(const std::uint8_t* address, std::uint8_t address_type,
                                   const std::uint8_t* data, std::size_t size, std::int8_t rssi,
                                   std::uint64_t now_ms) noexcept {
  if (!address || !data || size == 0U || size > 255U)
    return;
  std::array<std::uint8_t, 6> mac{};
  std::reverse_copy(address, address + mac.size(), mac.begin());
  if (std::all_of(mac.begin(), mac.end(), [](auto byte) { return byte == 0U; }))
    return;
  for (std::size_t i = 0; i < state_.count; ++i) {
    auto& entry = state_.devices[i];
    if (entry.mac == mac && entry.address_type == address_type) {
      DecodedClimate decoded{};
      const bool valid = decode(entry.kind, data, size, decoded);
      record(entry, decoded, valid, rssi, now_ms);
      return;
    }
  }
  DiscoveredClimateKind kind{};
  DecodedClimate decoded{};
  const bool named = tp357Name(data, size, kind);
  if (!named)
    kind = DiscoveredClimateKind::BthomeV2;
  const bool valid = decode(kind, data, size, decoded);
  if (!named && !valid)
    return;
  if (state_.count == state_.devices.size()) {
    increment(state_.capacity_drops);
    return;
  }
  auto& entry = state_.devices[state_.count++];
  entry.mac = mac;
  entry.address_type = address_type;
  entry.kind = kind;
  entry.first_seen_ms = now_ms;
  record(entry, decoded, valid, rssi, now_ms);
}

void BleDiscoveryRegistry::snapshot(std::uint64_t now_ms,
                                    BleDiscoverySnapshot& output) const noexcept {
  output = state_;
  output.captured_ms = now_ms;
}
} // namespace growbox::app::climate_io::native
