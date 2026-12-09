#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace growbox::app::climate_io::native {

// Diagnostic observer only. No selection, configuration or control authority.
enum class DiscoveredClimateKind : std::uint8_t { Tp357, Tp357s, BthomeV2 };

// Diagnostic-only reasons. No effect on decoder acceptance or measurement age.
enum class BthomeRejectReason : std::uint8_t {
  NoServiceData,
  TooShort,
  UnsupportedVersion,
  Encrypted,
  TruncatedObject,
  UnsupportedObject,
  MissingClimateMeasurement,
  Count
};

struct BleDiscoveredClimate {
  std::array<std::uint8_t, 6> mac{};
  std::uint8_t address_type = 0U;
  DiscoveredClimateKind kind = DiscoveredClimateKind::Tp357;
  std::uint32_t packets = 0U;
  std::uint32_t accepted = 0U;
  std::uint32_t rejected = 0U;
  std::array<std::uint32_t, static_cast<std::size_t>(BthomeRejectReason::Count)>
      bthome_reject_reasons{};
  std::uint64_t first_seen_ms = 0U;
  std::uint64_t last_seen_ms = 0U;
  std::uint64_t last_valid_ms = 0U;
  std::uint64_t max_valid_gap_ms = 0U;
  std::int8_t last_rssi = 127;
  std::int8_t min_rssi = 127;
  std::int8_t max_rssi = 127;
  float temperature_c = 0.0F;
  float humidity_pct = 0.0F;
  bool has_battery = false;
  std::uint8_t battery_pct = 0U;
};

struct BleDiscoverySnapshot {
  static constexpr std::size_t kCapacity = 12U;
  std::array<BleDiscoveredClimate, kCapacity> devices{};
  std::size_t count = 0U;
  std::uint32_t capacity_drops = 0U;
  std::uint32_t lock_drops = 0U;
  std::uint64_t captured_ms = 0U;
  // Boot-local scanner counters sampled independently of registry data.
  std::uint32_t scan_starts = 0U;
  std::uint32_t scan_errors = 0U;
  std::uint32_t scan_restarts = 0U;
  std::uint32_t scan_completes = 0U;
  std::uint32_t adv_lock_drops = 0U;
  std::uint32_t advertisements = 0U;
  std::uint32_t non_target_advertisements = 0U;
};

// Single writer, externally synchronized; fixed boot-local capacity.
// Never evict existing identities or reset their gaps silently.
class BleDiscoveryRegistry final {
public:
  void observe(const std::uint8_t* nimble_address, std::uint8_t address_type,
               const std::uint8_t* data, std::size_t size, std::int8_t rssi,
               std::uint64_t now_ms) noexcept;
  void snapshot(std::uint64_t now_ms, BleDiscoverySnapshot& output) const noexcept;

private:
  BleDiscoverySnapshot state_{};
};

static_assert(sizeof(BleDiscoverySnapshot) <= 1536U);
} // namespace growbox::app::climate_io::native
