#include "climate/input/ble/BleDiscoveryRegistry.h"
#include "climate/runtime/admin/BleDiscoveryJson.h"
#include <cstring>

#include <array>
#include <cassert>
#include <cstdint>

using namespace growbox::app::climate_io::native;

int main() {
  BleDiscoveryRegistry registry;
  BleDiscoverySnapshot view{};
  std::array<std::uint8_t, 6> mac{{0x38, 0x87, 0x11, 0x22, 0x33, 0x44}};
  // TP357S real hardware format: offset-zero, same decoder as existing input.
  const std::array<std::uint8_t, 27> tp{{0x02, 0x01, 0x06, 0x0e, 0x08, 'T',  'P',  '3',  '5',
                                         '7',  'S',  ' ',  '(',  '8',  '7',  '3',  '8',  ')',
                                         0x08, 0xff, 0xc2, 0xec, 0x00, 0x4a, 0x22, 0x0b, 0x01}};
  const std::array<std::uint8_t, 3> irrelevant{{0x02, 0x01, 0x06}};
  registry.observe(mac.data(), 1, irrelevant.data(), irrelevant.size(), -40, 100);
  registry.snapshot(100, view);
  assert(view.count == 0);
  registry.observe(mac.data(), 1, tp.data(), tp.size(), -47, 1000);
  registry.observe(mac.data(), 1, irrelevant.data(), irrelevant.size(), -65, 2000);
  registry.observe(mac.data(), 1, tp.data(), tp.size(), -50, 9000);
  registry.snapshot(12000, view);
  assert(view.count == 1 && view.captured_ms == 12000);
  const auto& row = view.devices[0];
  assert(row.mac[0] == 0x44 && row.mac[4] == 0x87 && row.mac[5] == 0x38);
  assert(row.kind == DiscoveredClimateKind::Tp357s);
  assert(row.packets == 3 && row.accepted == 2 && row.rejected == 1);
  assert(row.first_seen_ms == 1000 && row.last_valid_ms == 9000);
  assert(row.max_valid_gap_ms == 8000 && row.last_seen_ms == 9000);
  assert(row.last_rssi == -50 && row.min_rssi == -65 && row.max_rssi == -47);
  assert(row.has_battery && row.battery_pct == 100 && row.humidity_pct == 74.0F);
  registry.observe(mac.data(), 1, tp.data(), tp.size(), 127, 8000);
  registry.snapshot(13000, view);
  assert(view.devices[0].accepted == 2 && view.devices[0].last_valid_ms == 9000);
  using growbox::app::climate_io::runtime::admin::encodeBleDiscovery;
  std::array<char, 8192> json{};
  assert(encodeBleDiscovery(view, true, json.data(), json.size()) > 0);
  assert(std::strstr(json.data(), "\"mac\":\"44:33:22:11:87:38\""));
  assert(std::strstr(json.data(), "\"max_valid_gap_ms\":8000"));
  assert(std::strstr(json.data(), "\"reported_battery_pct\":100"));
  assert(encodeBleDiscovery(view, true, json.data(), 16) == 0 && json[0] == 0);
  // Address type is part of the observed identity.
  registry.observe(mac.data(), 0, tp.data(), tp.size(), 127, 13000);
  registry.snapshot(13000, view);
  assert(view.count == 2 && view.devices[1].last_rssi == 127);
  for (std::uint8_t i = 1; i <= 12; ++i) {
    mac[2] = i;
    registry.observe(mac.data(), 1, tp.data(), tp.size(), -60, 14000);
  }
  registry.snapshot(15000, view);
  assert(view.count == BleDiscoverySnapshot::kCapacity && view.capacity_drops == 2);
  assert(view.devices[0].accepted == 2);
  // Existing devices continue to be observed after saturation.
  mac[2] = 0x11;
  registry.observe(mac.data(), 1, tp.data(), tp.size(), -48, 16000);
  registry.snapshot(16000, view);
  assert(view.devices[0].accepted == 3 && view.devices[0].max_valid_gap_ms == 8000);
  assert(encodeBleDiscovery(view, true, json.data(), json.size()) > 0);
  BleDiscoveryRegistry unknown_battery;
  auto unknown = tp;
  unknown[24] = 0x23U;
  unknown_battery.observe(mac.data(), 0, unknown.data(), unknown.size(), -60, 1000);
  unknown_battery.snapshot(2000, view);
  assert(view.count == 1 && view.devices[0].accepted == 1 && !view.devices[0].has_battery &&
         view.devices[0].last_valid_ms == 1000);
  assert(encodeBleDiscovery(view, true, json.data(), json.size()) > 0);
  assert(std::strstr(json.data(), "\"reported_battery_pct\":null"));
  BleDiscoveryRegistry bthome;
  const std::array<std::uint8_t, 14> climate{
      {0x02, 0x01, 0x06, 0x0a, 0x16, 0xd2, 0xfc, 0x40, 0x02, 0xc4, 0x09, 0x03, 0xae, 0x15}};
  bthome.observe(mac.data(), 0, climate.data(), climate.size(), -60, 1000);
  bthome.snapshot(32000, view);
  assert(view.count == 1 && view.devices[0].kind == DiscoveredClimateKind::BthomeV2);
  assert(view.devices[0].accepted == 1 && !view.devices[0].has_battery);
  assert(encodeBleDiscovery(view, false, json.data(), json.size()) > 0);
  assert(std::strstr(json.data(), "\"max_valid_gap_ms\":31000"));
  assert(std::strstr(json.data(), "\"reported_battery_pct\":null"));
}
