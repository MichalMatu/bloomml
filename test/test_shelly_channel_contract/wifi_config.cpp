#include "climate/runtime/network/RuntimeWifiConfig.h"

#include <cassert>

namespace r = growbox::app::climate_io::runtime;

void testRuntimeWifiConfig() {
  r::RuntimeWifiConfig config{};
  assert(!r::validRuntimeWifiConfig(config));
  config.ssid.fill('s');
  config.password.fill('p');
  config.ssid_length = 32;
  config.password_length = 63;
  assert(r::validRuntimeWifiConfig(config));
  config.ssid_length = 33;
  assert(!r::validRuntimeWifiConfig(config));
  config.ssid_length = 1;
  config.password_length = 7;
  assert(!r::validRuntimeWifiConfig(config));
  config.password_length = 8;
  assert(r::validRuntimeWifiConfig(config));
  config.password_length = 64;
  assert(!r::validRuntimeWifiConfig(config));
  config.password_length = 8;
  config.password[0] = 0;
  assert(!r::validRuntimeWifiConfig(config));
  config.password[0] = 'p';
  config.ssid[0] = 0;
  assert(!r::validRuntimeWifiConfig(config));
}
