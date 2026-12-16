#include "climate/output/OutputTypes.h"
#include "climate/rf433/ClimateRf433EndpointRegistry.h"
#include "climate/rf433/Rf433HardwareConfig.h"
#include "climate/rf433/Rf433OutputTransport.h"
#include "climate/runtime/profile/RfOutputCatalog.h"

#include <cassert>
#include <cstddef>

namespace {

using growbox::app::climate_io::rf433::FrameConfig;
using growbox::app::climate_io::rf433::Rf433FrameSender;
using growbox::app::climate_io::rf433::Rf433OutputTransport;
using growbox::app::output::BinaryOutputState;
using growbox::app::output::OutputCommand;
using growbox::app::output::TransportError;
using growbox::app::output::TransportStatus;

bool sameFrame(const FrameConfig& lhs, const FrameConfig& rhs) {
  return lhs.key == rhs.key && lhs.repeat == rhs.repeat && lhs.pulse_us == rhs.pulse_us;
}

class FakeFrameSender final : public Rf433FrameSender {
public:
  bool transmitFrame(const FrameConfig& frame) noexcept override {
    ++calls;
    last = frame;
    return result;
  }

  bool result{true};
  std::size_t calls{0U};
  FrameConfig last{};
};

void expectMapping(Rf433OutputTransport& transport, FakeFrameSender& sender,
                   growbox::app::output::OutputEndpointId endpoint, BinaryOutputState state,
                   const FrameConfig& expected) {
  const auto before = sender.calls;
  const auto result = transport.send(OutputCommand{endpoint, state});
  assert(result.status == TransportStatus::Completed);
  assert(result.error == TransportError::None);
  assert(sender.calls == before + 1U);
  assert(sameFrame(sender.last, expected));
}

} // namespace

int main() {
  using namespace growbox::app::climate_io::rf433;

  FakeFrameSender sender;
  Rf433OutputTransport transport(sender);

  expectMapping(transport, sender, kRemoteSocket1ClimateEndpoint, BinaryOutputState::On,
                kRemoteSocket1On);
  expectMapping(transport, sender, kRemoteSocket1ClimateEndpoint, BinaryOutputState::Off,
                kRemoteSocket1Off);
  expectMapping(transport, sender, kRemoteSocket2ClimateEndpoint, BinaryOutputState::On,
                kRemoteSocket2On);
  expectMapping(transport, sender, kRemoteSocket2ClimateEndpoint, BinaryOutputState::Off,
                kRemoteSocket2Off);
  expectMapping(transport, sender, kRemoteSocket3ClimateEndpoint, BinaryOutputState::On,
                kRemoteSocket3On);
  expectMapping(transport, sender, kRemoteSocket3ClimateEndpoint, BinaryOutputState::Off,
                kRemoteSocket3Off);

  const auto before_invalid = sender.calls;
  auto result = transport.send(
      OutputCommand{growbox::app::output::kInvalidOutputEndpoint, BinaryOutputState::On});
  assert(result.status == TransportStatus::Failed);
  assert(result.error == TransportError::InvalidEndpoint);
  assert(sender.calls == before_invalid);

  result = transport.send(OutputCommand{99U, BinaryOutputState::Off});
  assert(result.status == TransportStatus::Failed);
  assert(result.error == TransportError::InvalidEndpoint);
  assert(sender.calls == before_invalid);

  result = transport.send(
      OutputCommand{kRemoteSocket1ClimateEndpoint, static_cast<BinaryOutputState>(0x7fU)});
  assert(result.status == TransportStatus::Failed);
  assert(result.error == TransportError::InvalidCommand);
  assert(sender.calls == before_invalid);

  {
    namespace ipo = growbox::ipo;
    namespace profile = growbox::app::climate_io::runtime::profile;
    using growbox::app::output::ConfiguredOutputEquipment;
    ConfiguredOutputEquipment::Bindings fixed{};
    fixed[0] = {ipo::Driver::Rf433BinarySocket, 1U, 1U, 1U, &transport};
    fixed[1] = {ipo::Driver::Rf433BinarySocket, 2U, 2U, 2U, &transport};
    fixed[2] = {ipo::Driver::Rf433BinarySocket, 3U, 3U, 3U, &transport};
    profile::RfOutputCatalog catalog;
    assert(catalog.bind(fixed, 3U, true, &transport));
    auto previous = catalog.selection();
    ipo::Inventory inv{};
    const ipo::Rf433Address custom{12345U, 54321U, 2U, 16U, 560U, 10U};
    inv.devices[inv.device_count++] = {1U, ipo::Driver::Rf433BinarySocket,
                                       ipo::rf433Locator(custom), true, custom};
    inv.actuators[inv.actuator_count++] = {1U, 1U, ipo::Channel::Switch, ipo::OutputRole::Heater,
                                           true};
    profile::RfOutputCatalog::Selection selection{};
    const auto before = sender.calls;
    assert(catalog.prepare(inv, selection) && selection.count == 1U && selection.frame_count == 1U);
    assert(sender.calls == before);
    auto route = selection.bindings[0];
    assert(!catalog.registered(route));
    assert(catalog.activate(selection) && catalog.matches(route, inv.devices[0]));
    expectMapping(transport, sender, route.adapter_endpoint, BinaryOutputState::Off,
                  {{54321U, 16U, 2U}, 10U, 560U});
    expectMapping(transport, sender, route.adapter_endpoint, BinaryOutputState::On,
                  {{12345U, 16U, 2U}, 10U, 560U});
    // Replacing a profile cannot transmit or leave a stale active custom slot.
    assert(catalog.activate(previous) && !catalog.registered(route));
    assert(transport.send({route.adapter_endpoint, BinaryOutputState::Off}).status ==
           TransportStatus::Failed);
    assert(sender.calls == before + 2U);
    inv.devices[0].rf433 = {906118656U, 42U, 2U, 32U, 560U, 10U};
    inv.devices[0].physical_locator = ipo::rf433Locator(inv.devices[0].rf433);
    inv.devices[inv.device_count++] = {2U, ipo::Driver::Rf433BinarySocket, 1U, true};
    assert(!catalog.prepare(inv, selection)); // custom/preset collision
    inv.device_count = 1U;
    inv.devices[0].rf433 = {1U, 2U, 2U, 32U, 2000U, 50U};
    inv.devices[0].physical_locator = ipo::rf433Locator(inv.devices[0].rf433);
    assert(!catalog.prepare(inv, selection)); // codec airtime budget
  }

  const auto before_failure = sender.calls;
  sender.result = false;
  result = transport.send(OutputCommand{kRemoteSocket1ClimateEndpoint, BinaryOutputState::On});
  assert(result.status == TransportStatus::Failed);
  assert(result.error == TransportError::IoFailure);
  assert(sender.calls == before_failure + 1U);

  return 0;
}
