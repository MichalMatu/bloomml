#include "climate/runtime/network/LocalWifiConfigRequest.h"
#include "climate/runtime/network/LocalWifiProfile.h"
#include "climate/runtime/network/WifiReadinessState.h"

#include <cstdlib>
#include <thread>

using namespace growbox::app::climate_io::runtime;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  LocalWifiProfile profile{};
  check(validLocalWifiProfile(profile));
  check(effectiveLocalWifiMode(profile, false) == LocalWifiMode::Ap);
  profile.mode = LocalWifiMode::Sta;
  check(!validLocalWifiProfile(profile));
  check(effectiveLocalWifiMode(profile, false) == LocalWifiMode::Ap);
  profile.station.ssid[0] = 'a';
  profile.station.ssid_length = 1U;
  profile.station.password.fill('x');
  profile.station.password_length = 8U;
  check(validLocalWifiProfile(profile));
  check(validLocalSetupAp(profile.station));
  profile.station.password_length = 0U;
  check(validLocalSetupAp(profile.station));
  check(!validRuntimeWifiConfig(profile.station));
  profile.station.password_length = 7U;
  check(!validLocalSetupAp(profile.station));
  profile.station.password_length = 16U;
  check(validLocalSetupAp(profile.station));
  check(effectiveLocalWifiMode(profile, false) == LocalWifiMode::ApSta);
  check(effectiveLocalWifiMode(profile, true) == LocalWifiMode::Sta);
  profile.mode = LocalWifiMode::ApSta;
  check(effectiveLocalWifiMode(profile, false) == LocalWifiMode::ApSta);
  check(effectiveLocalWifiMode(profile, true) == LocalWifiMode::ApSta);
  profile.mode = static_cast<LocalWifiMode>(0U);
  check(!validLocalWifiProfile(profile));
  check(effectiveLocalWifiMode(profile, true) == LocalWifiMode::Ap);
  check(localWifiModeName(profile.mode) == nullptr);

  check(decodeLocalWifiRequest("ap", profile));
  check(profile.mode == LocalWifiMode::Ap && profile.station.password_length == 0U);
  check(decodeLocalWifiRequest("sta 61 3132333435363738", profile));
  check(profile.mode == LocalWifiMode::Sta && profile.station.ssid[0] == 'a');
  check(decodeLocalWifiRequest("ap_sta 61 3132333435363738", profile));
  check(profile.mode == LocalWifiMode::ApSta);
  for (auto invalid : {"", "ap extra", "sta ", "sta 00 3132333435363738", "ap_sta 61 313233",
                       "sta 61 3132333435363738 "}) {
    check(!decodeLocalWifiRequest(invalid, profile));
    check(profile.station.password_length == 0U && profile.mode == LocalWifiMode::Ap);
  }

  bool internet_time = false;
  check(decodeInternetTimeRequest("internet_time on", internet_time) && internet_time);
  check(decodeInternetTimeRequest("internet_time off", internet_time) && !internet_time);
  for (auto invalid : {"internet_time", "internet_time true", "internet_time on ",
                       "internet_time offx", "internet_time 1", "internet_time on\n"}) {
    internet_time = true;
    check(!decodeInternetTimeRequest(invalid, internet_time) && !internet_time);
  }

  const bool outputs_locked = false;
  const bool outputs_active = true;
  check(
      decodeServiceInternetTimeRequest("wifi internet_time off", &outputs_locked, internet_time) &&
      !internet_time);
  check(decodeServiceInternetTimeRequest("wifi internet_time on", &outputs_locked, internet_time) &&
        internet_time);
  for (const auto* output_state : {&outputs_active, static_cast<const bool*>(nullptr)}) {
    internet_time = true;
    check(
        !decodeServiceInternetTimeRequest("wifi internet_time off", output_state, internet_time) &&
        !internet_time);
  }
  for (auto invalid : {"internet_time off", "wifi internet_time off ", "wifi internet_time 0",
                       "wifi internet_time status", "wifi provision", "wifi internet_time onx"}) {
    internet_time = true;
    check(!decodeServiceInternetTimeRequest(invalid, &outputs_locked, internet_time) &&
          !internet_time);
  }

  RuntimeWifiConfig ap_password{};
  check(decodeLocalApPassword("ap_password", ap_password));
  check(ap_password.password_length == 0U);
  check(decodeLocalApPassword("ap_password abcdefgh", ap_password));
  check(ap_password.password_length == 8U && ap_password.password[0] == 'a');
  check(!decodeLocalApPassword("ap_password short", ap_password));
  check(!decodeLocalApPassword("ap_password ", ap_password));
  check(!decodeLocalApPassword("ap_passwordabcdefgh", ap_password));
  check(!decodeLocalApPassword("ap_password abcdefg\n", ap_password));

  WifiReadinessState state;
  check(!state.read().ready && state.read().generation == 0U);
  state.observe(false);
  check(state.read().generation == 0U);
  state.observe(true);
  check(state.read().ready && state.read().generation == 1U);
  state.observe(true);
  check(state.read().generation == 1U);
  state.observe(false);
  state.observe(true);
  check(state.read().ready && state.read().generation == 3U);
  std::thread writer([&] {
    for (unsigned i = 0; i < 10000U; ++i) {
      state.observe(false);
      state.observe(true);
    }
  });
  std::uint32_t last = 0U;
  for (unsigned i = 0; i < 20000U; ++i) {
    const auto sample = state.read();
    check(sample.generation >= last);
    check(sample.ready == ((sample.generation & 1U) != 0U));
    last = sample.generation;
  }
  writer.join();
  check(state.read().generation == 20003U);

  const std::array<std::uint8_t, 4U> first{192U, 168U, 1U, 20U};
  const std::array<std::uint8_t, 4U> second{192U, 168U, 1U, 21U};
  state.observe(true, first);
  check(state.read().ready && state.read().generation == 20004U && state.read().ipv4 == first);
  state.observe(true, first);
  check(state.read().generation == 20004U);
  state.observe(true, second);
  check(state.read().ready && state.read().generation == 20005U && state.read().ipv4 == second);
  state.observe(false, second);
  check(!state.read().ready && state.read().generation == 20006U &&
        state.read().ipv4 == std::array<std::uint8_t, 4U>{});
}
