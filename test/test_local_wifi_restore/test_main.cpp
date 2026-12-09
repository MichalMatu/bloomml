#include "climate/runtime/network/LocalWifiRestore.h"
#include "climate/runtime/network/LocalWifiRetry.h"
#include <cassert>
#include <cstdlib>

using namespace growbox::app::climate_io::runtime;
namespace {
void require(bool ok) {
  if (!ok)
    std::abort();
}
struct Radio {
  WifiReadiness sta{true, 5U, {1, 2, 3, 4}};
  WifiReadiness ap{true, 1U, {192, 168, 4, 1}};
  bool accepts{};
  bool matches{true};
  unsigned calls{};
  LocalWifiMode installed_mode{LocalWifiMode::ApSta};
  char installed_password{'c'};
  WifiReadiness readiness() const noexcept {
    return sta;
  }
  WifiReadiness apReadiness() const noexcept {
    return ap;
  }
  bool matchesLocalStation(const RuntimeWifiConfig&) const noexcept {
    return matches;
  }
  bool applyLocal(const LocalWifiProfile& p) noexcept {
    ++calls;
    if (!accepts)
      return false;
    installed_mode = p.mode;
    installed_password = p.station.password[0];
    return true;
  }
};
LocalWifiProfile saved(LocalWifiMode mode) {
  LocalWifiProfile p{};
  p.mode = mode;
  p.station.ssid[0] = 'a';
  p.station.ssid_length = 1U;
  p.station.password.fill('s');
  p.station.password_length = 8U;
  return p;
}
} // namespace

int main() {
  {
    LocalWifiRetry retry;
    require(retry.due(0U));
    retry.attempted(1'000U, true);
    for (unsigned tick = 1U; tick < 30U; ++tick)
      require(!retry.due(1'000U + tick * 1'000U));
    require(!retry.due(30'999U));
    require(retry.due(31'000U));
    retry.attempted(31'000U, false);
    require(!retry.due(40'999U));
    require(retry.due(41'000U));
    retry.attempted(41'000U, true);
    require(!retry.due(40'000U)); // clock regression cannot trigger a retry
    retry.matched();
    require(retry.due(42'000U)); // first new outage gets one prompt attempt
    retry.attempted(42'000U, true);
    require(!retry.due(42'001U));
  }
  for (auto mode : {LocalWifiMode::Sta, LocalWifiMode::ApSta, LocalWifiMode::Ap}) {
    auto p = saved(mode);
    Radio r;
    LocalWifiRestore restore;
    restore.begin();
    restore.step(r, p);
    require(restore.pending() && r.calls == 1U && r.installed_password == 'c');
    // A matching SSID / stale readiness never bypasses failed reinstall.
    for (unsigned i = 0; i < 9U; ++i)
      restore.step(r, p);
    require(restore.pending() && r.calls == 1U);
    restore.step(r, p);
    require(restore.pending() && r.calls == 2U);
    r.accepts = true;
    for (unsigned i = 0; i < 10U; ++i)
      restore.step(r, p);
    require(restore.pending() && r.calls == 3U && r.installed_mode == mode);
    require(r.installed_password == 's');
    restore.step(r, p);
    require(restore.pending() && r.calls == 3U);
    if (mode == LocalWifiMode::Ap)
      r.sta.ready = false;
    else {
      ++r.sta.generation;
      r.matches = false;
      restore.step(r, p);
      require(restore.pending());
      r.matches = true;
    }
    restore.step(r, p);
    require(!restore.pending() && r.calls == 3U);
    // New successful candidate clears old recovery; no subsequent replay.
    restore.begin();
    restore.clear();
    restore.step(r, p);
    require(!restore.pending() && r.calls == 3U);
  }
  // An accepted connect request without fresh IP is not restoration.
  Radio r;
  r.accepts = true;
  auto p = saved(LocalWifiMode::Sta);
  LocalWifiRestore restore;
  restore.begin();
  restore.step(r, p);
  for (unsigned i = 0; i < 29U; ++i)
    restore.step(r, p);
  require(restore.pending() && r.calls == 1U);
  restore.step(r, p);
  require(restore.pending() && r.calls == 2U);
  ++r.sta.generation;
  restore.step(r, p);
  require(!restore.pending());
}
