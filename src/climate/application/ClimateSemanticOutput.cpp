#include "climate/application/ClimateSemanticOutput.h"

#include <algorithm>
#include <cmath>

namespace growbox::app::climate_io {

ClimateSemanticOutputConfigStatus
validateClimateSemanticOutputConfig(const ClimateSemanticOutputConfig& config) noexcept {
  std::array<ClimateEndpointId, ::growbox::app::output::kOutputEndpointCapacity> seen{};
  std::size_t count = 0;
  for (const auto& group : config.roles) {
    if (group.count > group.endpoints.size())
      return ClimateSemanticOutputConfigStatus::EnabledRoleUnmapped;
    for (std::size_t i = 0; i < group.count; ++i) {
      const auto endpoint = group.endpoints[i];
      if (endpoint == kUnmappedClimateEndpoint || count == seen.size())
        return ClimateSemanticOutputConfigStatus::EnabledRoleUnmapped;
      for (std::size_t j = 0; j < count; ++j)
        if (seen[j] == endpoint)
          return ClimateSemanticOutputConfigStatus::DuplicateEndpoint;
      seen[count++] = endpoint;
    }
  }
  return ClimateSemanticOutputConfigStatus::Ok;
}

bool bindClimateRole(ClimateSemanticOutputConfig& config, ClimateActuatorRole role,
                     ClimateEndpointId endpoint) noexcept {
  const auto index = climateRoleIndex(role);
  if (index >= config.roles.size() || endpoint == kUnmappedClimateEndpoint ||
      validateClimateSemanticOutputConfig(config) != ClimateSemanticOutputConfigStatus::Ok)
    return false;
  std::size_t total = 0;
  for (std::size_t r = 0; r < config.roles.size(); ++r) {
    const auto& group = config.roles[r];
    total += group.count;
    for (std::size_t i = 0; i < group.count; ++i)
      if (group.endpoints[i] == endpoint)
        return r == index;
  }
  if (total == ::growbox::app::output::kOutputEndpointCapacity)
    return false;
  auto& group = config.roles[index];
  group.endpoints[group.count++] = endpoint;
  return true;
}

bool unbindClimateRole(ClimateSemanticOutputConfig& config, ClimateActuatorRole role) noexcept {
  const std::size_t index = climateRoleIndex(role);
  if (index >= config.roles.size()) {
    return false;
  }
  config.roles[index] = {};
  return true;
}

bool MappedClimateRoleDriver::apply(ClimateActuatorRole role, float level,
                                    std::uint64_t monotonic_ms) noexcept {
  if (config_status_ != ClimateSemanticOutputConfigStatus::Ok || !std::isfinite(level)) {
    return false;
  }

  const std::size_t index = climateRoleIndex(role);
  if (index >= config_.roles.size()) {
    return false;
  }

  const float normalized = std::clamp(level, 0.0F, 1.0F);
  const ClimateRoleEndpointMapping& mapping = config_.roles[index];
  if (!mapping.count)
    return normalized == 0.0F;
  bool ok = true;
  for (std::size_t i = 0; i < mapping.count; ++i)
    ok = endpoint_.write(mapping.endpoints[i], normalized, monotonic_ms) && ok;
  return ok;
}

bool MappedClimateRoleDriver::forceSafeOff(ClimateActuatorRole role,
                                           std::uint64_t monotonic_ms) noexcept {
  if (config_status_ != ClimateSemanticOutputConfigStatus::Ok) {
    return false;
  }
  const std::size_t index = climateRoleIndex(role);
  if (index >= config_.roles.size()) {
    return false;
  }
  const ClimateRoleEndpointMapping& mapping = config_.roles[index];
  bool ok = true;
  for (std::size_t i = 0; i < mapping.count; ++i)
    ok = endpoint_.forceOff(mapping.endpoints[i], monotonic_ms) && ok;
  return ok;
}

} // namespace growbox::app::climate_io
