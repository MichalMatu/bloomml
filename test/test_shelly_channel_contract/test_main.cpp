#include "climate/output/transport/ShellyChannelContract.h"

#include <cassert>
#include <limits>

namespace output = growbox::app::output;

void testShellyRpcTransaction();
void testShellyMaintenanceAdapter();
void testShellyReadOnlyMailbox();
void testRuntimeWifiConfig();
void testRuntimeWifiProvisioning();
void testRuntimeWifiPrivateIngress();
void testShellyReadOnlyProbe();

int main() {
  testShellyRpcTransaction();
  testShellyMaintenanceAdapter();
  testShellyReadOnlyMailbox();
  testRuntimeWifiConfig();
  testRuntimeWifiProvisioning();
  testRuntimeWifiPrivateIngress();
  testShellyReadOnlyProbe();
  using output::ShellyAdmission;
  for (auto gen : {3U, 4U}) {
    for (unsigned id = 0U; id < (gen == 3U ? 1U : 4U); ++id) {
      output::ShellyChannel channel{{0x02U, 2U, 3U, 4U, 5U, 6U},
                                    static_cast<std::uint8_t>(gen),
                                    static_cast<std::uint8_t>(id),
                                    true};
      output::ShellyBinding binding{1U, channel};
      output::OutputCommand cmd{};
      cmd.endpoint = 1U;
      cmd.state = output::BinaryOutputState::On;
      assert(output::admitShellyCommand(binding, channel, cmd) == ShellyAdmission::Accepted);
      auto observed = channel;
      observed.mac[5] = 9U;
      assert(output::admitShellyCommand(binding, observed, cmd) ==
             ShellyAdmission::IdentityMismatch);
      observed = channel;
      observed.component = static_cast<std::uint8_t>((id + 1U) % 4U);
      assert(output::admitShellyCommand(binding, observed, cmd) ==
             ShellyAdmission::IdentityMismatch);
      binding.channel.actuator = false;
      assert(output::admitShellyCommand(binding, channel, cmd) == ShellyAdmission::MeterOnly);
      binding.channel.actuator = true;
      cmd.endpoint = 2U;
      assert(output::admitShellyCommand(binding, channel, cmd) == ShellyAdmission::InvalidCommand);
      cmd.endpoint = 1U;
      output::ShellySwitchReadback readback{channel, true, true, true, 12.5F};
      assert(output::verifyShellyReadback(binding, cmd, readback) == ShellyAdmission::Accepted);
      readback.available = false;
      assert(output::verifyShellyReadback(binding, cmd, readback) ==
             ShellyAdmission::MissingStatus);
      readback.available = true;
      readback.output = false;
      assert(output::verifyShellyReadback(binding, cmd, readback) ==
             ShellyAdmission::StateMismatch);
      cmd.state = output::BinaryOutputState::Off;
      assert(output::verifyShellyReadback(binding, cmd, readback) == ShellyAdmission::Accepted);
      readback.power_w = std::numeric_limits<float>::quiet_NaN();
      assert(output::verifyShellyReadback(binding, cmd, readback) ==
             ShellyAdmission::MissingStatus);
    }
  }
  // The supported Gen3 subset is channel 0; Gen4 supports 0..3.
  // This constraint applies consistently to direct bindings, RPC and workers.
  output::ShellyChannel invalid_gen3{{2U, 2U, 3U, 4U, 5U, 6U}, 3U, 1U, true};
  assert(!output::validShellyChannel(invalid_gen3));
  auto valid_gen3 = invalid_gen3;
  valid_gen3.component = 0U;
  assert(output::validShellyChannel(valid_gen3));
  auto invalid_gen4 = valid_gen3;
  invalid_gen4.generation = 4U;
  invalid_gen4.component = 4U;
  assert(!output::validShellyChannel(invalid_gen4));
  output::OutputCommand cmd{};
  cmd.endpoint = 1U;
  assert(output::admitShellyCommand({1U, invalid_gen3}, invalid_gen3, cmd) ==
         output::ShellyAdmission::InvalidBinding);
  assert(!output::validShellyChannel({}));
  return 0;
}
