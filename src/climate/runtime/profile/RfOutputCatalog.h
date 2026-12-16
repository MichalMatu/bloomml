#pragma once
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/rf433/Rf433HardwareConfig.h"
#include "climate/rf433/Rf433OutputTransport.h"

namespace growbox::app::climate_io::runtime::profile {
class RfOutputCatalog final {
public:
  using Bindings = output::ConfiguredOutputEquipment::Bindings;
  using Transport = rf433::Rf433OutputTransport;
  struct Selection {
    Bindings bindings{};
    std::size_t count{};
    Transport::CustomBindings frames{};
    std::size_t frame_count{};
  };
  bool bind(const Bindings& bindings, std::size_t count, bool radio_ready,
            Transport* transport = nullptr) noexcept {
    if (bound_ || !count || count > bindings.size())
      return false;
    for (std::size_t i = 0; i < count; ++i) {
      const auto& a = bindings[i];
      if (a.driver != ::growbox::ipo::Driver::Rf433BinarySocket || !a.locator || !a.adapter ||
          (transport && a.adapter != transport) || !output::isValidOutputEndpoint(a.endpoint) ||
          !output::isValidOutputEndpoint(a.adapter_endpoint))
        return false;
      for (std::size_t j = 0; j < i; ++j) {
        const auto& b = bindings[j];
        if (a.locator == b.locator || a.endpoint == b.endpoint ||
            (a.adapter == b.adapter && a.adapter_endpoint == b.adapter_endpoint))
          return false;
      }
    }
    fixed_.bindings = bindings;
    fixed_.count = count;
    active_ = fixed_;
    transport_ = transport;
    bound_ = true;
    radio_ready_ = radio_ready;
    return true;
  }
  bool prepare(const ::growbox::ipo::Inventory& inventory, Selection& result) const noexcept {
    using namespace ::growbox::ipo;
    result = {};
    if (!bound_ || !transport_ || validateInventory(inventory) != GraphStatus::Ok)
      return false;
    // Reject malformed frames, codec airtime violations and RF command
    // collisions across every declared device, including disabled ones.
    std::array<Rf433Address, kMaxDevices> addresses{};
    std::size_t n = 0;
    for (std::size_t i = 0; i < inventory.device_count; ++i) {
      const auto& d = inventory.devices[i];
      if (d.driver != Driver::Rf433BinarySocket)
        continue;
      Rf433Address a = d.rf433;
      if (!customRf433Locator(d.physical_locator)) {
        const rf433::RemoteSocketHardwareConfig* preset = nullptr;
        switch (d.physical_locator) {
        case 1U:
          preset = &rf433::kRemoteSocket1;
          break;
        case 2U:
          preset = &rf433::kRemoteSocket2;
          break;
        case 3U:
          preset = &rf433::kRemoteSocket3;
          break;
        default:
          return false;
        }
        a = {preset->on.key.code,       preset->off.key.code, preset->on.key.protocol,
             preset->on.key.bit_length, preset->on.pulse_us,  preset->on.repeat};
      }
      const auto frames = framePair(a, 0x4000U);
      rf433::EncodedFrame encoded{};
      if (rf433::encodeFrame(frames.on, encoded) != rf433::CodecStatus::Ok ||
          rf433::encodeFrame(frames.off, encoded) != rf433::CodecStatus::Ok)
        return false;
      for (std::size_t j = 0; j < n; ++j)
        if (rf433Overlap(addresses[j], a))
          return false;
      addresses[n++] = a;
    }
    const auto plan = buildOutputPlan(inventory);
    if (!plan.valid())
      return false;
    for (std::size_t i = 0; i < plan.count; ++i) {
      const auto& e = plan.entries[i];
      if (e.driver != Driver::Rf433BinarySocket)
        continue;
      if (customRf433Locator(e.physical_locator)) {
        const auto* d = findDevice(inventory, e.device_id);
        if (!d || result.frame_count >= result.frames.size())
          return false;
        const auto ep = static_cast<output::OutputEndpointId>(0x4000U + result.frame_count);
        result.frames[result.frame_count++] = framePair(d->rf433, ep);
        result.bindings[result.count++] = {e.driver, e.physical_locator, ep, ep, transport_};
      } else {
        const auto* route = byLocator(fixed_, e.physical_locator);
        if (!route)
          return false;
        result.bindings[result.count++] = *route;
      }
    }
    return true;
  }
  // Existing activation transaction owns replacement and restoration. The
  // prepare step is side-effect-free and never changes the old OFF route.
  bool activate(const Selection& candidate) noexcept {
    if (!transport_ || !transport_->replaceCustom(candidate.frames, candidate.frame_count))
      return false;
    active_ = candidate;
    return true;
  }
  const Selection& selection() const noexcept {
    return active_;
  }
  bool radioReady() const noexcept {
    return radio_ready_;
  }
  bool ready(const output::OutputAdapterBinding& route) const noexcept {
    return radio_ready_ && registered(route);
  }
  const Bindings& registeredCatalog(std::size_t& count) const noexcept {
    count = active_.count;
    return active_.bindings;
  }
  bool registered(const output::OutputAdapterBinding& route) const noexcept {
    const auto* a = byLocator(active_, route.locator);
    if (!a || a->driver != route.driver || a->endpoint != route.endpoint ||
        a->adapter_endpoint != route.adapter_endpoint || a->adapter != route.adapter)
      return false;
    if (!::growbox::ipo::customRf433Locator(route.locator))
      return true;
    for (std::size_t i = 0; i < active_.frame_count; ++i)
      if (active_.frames[i].endpoint == route.adapter_endpoint)
        return transport_ && transport_->matchesCustom(active_.frames[i]);
    return false;
  }
  bool matches(const output::OutputAdapterBinding& route,
               const ::growbox::ipo::Device& d) const noexcept {
    if (!registered(route) || d.physical_locator != route.locator)
      return false;
    return !::growbox::ipo::customRf433Locator(route.locator) ||
           (transport_ && transport_->matchesCustom(framePair(d.rf433, route.adapter_endpoint)));
  }
  const output::OutputAdapterBinding* byLocator(std::uint32_t slot) const noexcept {
    return byLocator(active_, slot);
  }

private:
  static Transport::CustomBinding framePair(const ::growbox::ipo::Rf433Address& a,
                                            output::OutputEndpointId ep) noexcept {
    return {ep,
            {{a.on, a.bits, a.protocol}, a.repeat, a.pulse_us},
            {{a.off, a.bits, a.protocol}, a.repeat, a.pulse_us}};
  }
  static const output::OutputAdapterBinding* byLocator(const Selection& selection,
                                                       std::uint32_t slot) noexcept {
    for (std::size_t i = 0; i < selection.count; ++i)
      if (selection.bindings[i].locator == slot)
        return &selection.bindings[i];
    return nullptr;
  }
  Selection fixed_{}, active_{};
  Transport* transport_{};
  bool bound_{};
  bool radio_ready_{};
};
} // namespace growbox::app::climate_io::runtime::profile
