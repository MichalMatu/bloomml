#pragma once

#include "climate/output/policy/OutputPolicyConfig.h"
#include "climate/runtime/admin/EspNativeAdmin.h"
#include "climate/runtime/admin/NativeAdminOrigin.h"
#include "climate/runtime/network/ShellyCommissioningConfig.h"

#include <algorithm>

namespace growbox::app::climate_io::runtime::admin {

// Supplied only by an explicitly authorized local commissioning owner.
// All pointed-to objects and strings must be immutable and firmware-lived.
// No default provider, storage, network ingress or embedded secrets.
struct NativeCommissioningMaterial {
  ShellyCommissioningConfig shelly{};
  const LocalPasswordRecord* password{};
  LocalSessionCrypto::EntropySource entropy{};
  HttpsIdentity identity{};
  std::string_view origin{};
  const NativeAdminAsset* assets{};
  std::size_t asset_count{};
  EspNativeAdmin::EnabledReader enabled{};
  EspNativeAdmin::EndpointReady endpoint_ready{};
  // Nonblocking, local operator reference for this exact captured sample.
  bool (*clock_reference)(const CycleSnapshot&, std::uint64_t&) noexcept = nullptr;

  bool validFor(const output::OutputPolicyConfig& policy) const noexcept {
    std::array<std::uint8_t, 4U> origin_ip{};
    if (!shelly.valid() || !password || password->version != LocalPasswordRecord::kVersion ||
        !entropy || !identity.certificate || !identity.certificate_size || !identity.private_key ||
        !identity.private_key_size || !parseNativeAdminOrigin(origin, origin_ip) || !assets ||
        asset_count == 0U || asset_count > 32U || !enabled || !endpoint_ready || !clock_reference ||
        std::all_of(password->salt.begin(), password->salt.end(), [](auto b) { return b == 0U; }) ||
        std::all_of(password->digest.begin(), password->digest.end(),
                    [](auto b) { return b == 0U; }))
      return false;
    bool actuator = false;
    for (std::size_t i = 0U; i < shelly.targets.count; ++i) {
      // Commissioning inventory is deliberately disjoint from role-bound
      // console/automatic output commands.
      if (output::findOutputPolicyEndpoint(policy, shelly.endpoints[i]))
        return false;
      actuator |= shelly.targets.locations[i].channel.actuator;
    }
    return actuator;
  }
};

} // namespace growbox::app::climate_io::runtime::admin
