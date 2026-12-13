#pragma once

#include "climate/output/OutputExecution.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace growbox::app::output {

// Transport-neutral, bounded identity. Network location is supplied by the
// future RPC client; it is not the identity or authorization of a channel.
inline constexpr std::size_t kShellyChannelCapacity = 6U;

struct ShellyChannel {
  std::array<std::uint8_t, 6U> mac{};
  std::uint8_t generation{};
  std::uint8_t component{};
  bool actuator{};
};

inline bool validShellyChannel(const ShellyChannel& channel) noexcept {
  bool any = false;
  bool all_ff = true;
  for (auto byte : channel.mac) {
    any |= byte != 0U;
    all_ff &= byte == 255U;
  }
  return any && !all_ff && (channel.mac[0] & 1U) == 0U &&
         ((channel.generation == 3U && channel.component == 0U) ||
          (channel.generation == 4U && channel.component < 4U));
}

inline bool sameShellyChannel(const ShellyChannel& a, const ShellyChannel& b) noexcept {
  return a.mac == b.mac && a.generation == b.generation && a.component == b.component;
}

struct ShellyBinding {
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  ShellyChannel channel{};
};

struct ShellyMeterValue {
  bool available{};
  float value{};
};

struct ShellySwitchReadback {
  ShellyChannel channel{};
  bool available{};
  bool output{};
  bool has_power{};
  float power_w{};
  ShellyMeterValue voltage_v{};
  ShellyMeterValue current_a{};
  ShellyMeterValue energy_wh{};
  ShellyMeterValue temperature_c{};
};

enum class ShellyAdmission : std::uint8_t {
  Accepted,
  InvalidBinding,
  MeterOnly,
  IdentityMismatch,
  InvalidCommand,
  MissingStatus,
  StateMismatch
};

inline ShellyAdmission admitShellyCommand(const ShellyBinding& binding,
                                          const ShellyChannel& observed,
                                          const OutputCommand& command) noexcept {
  if (!validShellyChannel(binding.channel) || !isValidOutputEndpoint(binding.endpoint))
    return ShellyAdmission::InvalidBinding;
  if (!binding.channel.actuator)
    return ShellyAdmission::MeterOnly;
  if (!validShellyChannel(observed) || !sameShellyChannel(binding.channel, observed))
    return ShellyAdmission::IdentityMismatch;
  if (command.endpoint != binding.endpoint ||
      (command.state != BinaryOutputState::Off && command.state != BinaryOutputState::On))
    return ShellyAdmission::InvalidCommand;
  return ShellyAdmission::Accepted;
}

// Set acknowledgement alone is not confirmation; compare a fresh status from
// the same device/channel. A reported relay state is NOT independent evidence.
inline ShellyAdmission verifyShellyReadback(const ShellyBinding& binding,
                                            const OutputCommand& command,
                                            const ShellySwitchReadback& status) noexcept {
  const auto admitted = admitShellyCommand(binding, status.channel, command);
  if (admitted != ShellyAdmission::Accepted)
    return admitted;
  if (!status.available || (status.has_power && !std::isfinite(status.power_w)))
    return ShellyAdmission::MissingStatus;
  if (status.output != (command.state == BinaryOutputState::On))
    return ShellyAdmission::StateMismatch;
  return ShellyAdmission::Accepted;
}

} // namespace growbox::app::output
