#include "climate/runtime/network/RuntimeWifiProvisioning.h"

#include <cassert>
#include <string>

namespace r = growbox::app::climate_io::runtime;

void testRuntimeWifiProvisioning() {
  r::RuntimeWifiConfig config{};
  auto decode = [&](const std::string& value) {
    return r::decodeRuntimeWifiProvisioning(value.data(), value.size(), config);
  };
  auto cleared = [&] {
    assert(config.ssid_length == 0U && config.password_length == 0U);
    for (auto byte : config.ssid)
      assert(byte == 0U);
    for (auto byte : config.password)
      assert(byte == 0U);
  };
  // Synthetic values, never real network credentials.
  assert(decode("4142 3132333435363738"));
  assert(config.ssid_length == 2U && config.password_length == 8U);
  assert(config.ssid[0] == 'A' && config.ssid[1] == 'B' && config.password[7] == '8');
  for (const auto* invalid :
       {"41 313233343536373", "41 313233343536373Z", "00 3132333435363738", "41 0032333435363738",
        "41 3132333435363738 ", "41 3132333435363738\n", "41  3132333435363738",
        "4 3132333435363738"}) {
    assert(decode("4142 3132333435363738"));
    assert(!decode(invalid));
    cleared();
  }
  std::string max_frame;
  for (unsigned i = 0; i < 32U; ++i)
    max_frame += "41";
  max_frame += " ";
  for (unsigned i = 0; i < 63U; ++i)
    max_frame += "70";
  assert(decode(max_frame));
  assert(config.ssid_length == 32U && config.password_length == 63U);
  assert(!decode(max_frame + "70"));
  cleared();
  assert(decode("41 3132333435363738"));
  r::clearRuntimeWifiConfig(config);
  cleared();
  assert(!r::decodeRuntimeWifiProvisioning(nullptr, 19U, config));
  cleared();
}
