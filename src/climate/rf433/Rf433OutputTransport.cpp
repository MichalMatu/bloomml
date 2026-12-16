#include "climate/rf433/Rf433OutputTransport.h"

#include "climate/rf433/ClimateRf433EndpointRegistry.h"

namespace growbox::app::climate_io::rf433 {

bool Rf433OutputTransport::replaceCustom(const CustomBindings& bindings,
                                         std::size_t count) noexcept {
  if (count > bindings.size())
    return false;
  for (std::size_t i = 0; i < count; ++i) {
    const auto& b = bindings[i];
    EncodedFrame encoded{};
    if (!output::isValidOutputEndpoint(b.endpoint) || findClimateRf433Endpoint(b.endpoint) ||
        b.on.key == b.off.key || encodeFrame(b.on, encoded) != CodecStatus::Ok ||
        encodeFrame(b.off, encoded) != CodecStatus::Ok)
      return false;
    for (std::size_t j = 0; j < i; ++j)
      if (bindings[j].endpoint == b.endpoint || bindings[j].on.key == b.on.key ||
          bindings[j].on.key == b.off.key || bindings[j].off.key == b.on.key ||
          bindings[j].off.key == b.off.key)
        return false;
  }
  custom_ = bindings;
  custom_count_ = count;
  return true;
}
bool Rf433OutputTransport::matchesCustom(const CustomBinding& binding) const noexcept {
  const auto same = [](const FrameConfig& a, const FrameConfig& b) {
    return a.key == b.key && a.repeat == b.repeat && a.pulse_us == b.pulse_us;
  };
  for (std::size_t i = 0; i < custom_count_; ++i)
    if (custom_[i].endpoint == binding.endpoint)
      return same(custom_[i].on, binding.on) && same(custom_[i].off, binding.off);
  return false;
}

::growbox::app::output::TxResult
Rf433OutputTransport::send(const ::growbox::app::output::OutputCommand& command) noexcept {
  using ::growbox::app::output::BinaryOutputState;
  using ::growbox::app::output::TransportError;
  using ::growbox::app::output::TransportStatus;

  switch (command.state) {
  case BinaryOutputState::Off:
  case BinaryOutputState::On:
    break;
  default:
    return {TransportStatus::Failed, TransportError::InvalidCommand};
  }

  const FrameConfig* frame = nullptr;
  const auto* binding = findClimateRf433Endpoint(command.endpoint);
  if (binding && binding->hardware)
    frame =
        command.state == BinaryOutputState::On ? &binding->hardware->on : &binding->hardware->off;
  else
    for (std::size_t i = 0; i < custom_count_; ++i)
      if (custom_[i].endpoint == command.endpoint)
        frame = command.state == BinaryOutputState::On ? &custom_[i].on : &custom_[i].off;
  if (!frame)
    return {TransportStatus::Failed, TransportError::InvalidEndpoint};
  if (!sender_.transmitFrame(*frame)) {
    return {TransportStatus::Failed, TransportError::IoFailure};
  }
  return {TransportStatus::Completed, TransportError::None};
}

} // namespace growbox::app::climate_io::rf433
