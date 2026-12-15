#include "climate/output/transport/ShellyRpcCodec.h"

#include <cJSON.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>

namespace growbox::app::output {
namespace {
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

bool uniqueObject(const cJSON* object) noexcept {
  if (!cJSON_IsObject(object))
    return false;
  const cJSON* a = nullptr;
  cJSON_ArrayForEach(a, object) {
    if (!a->string)
      return false;
    for (const cJSON* b = a->next; b; b = b->next)
      if (!b->string || std::strcmp(a->string, b->string) == 0)
        return false;
  }
  return true;
}
const cJSON* field(const cJSON* object, const char* key) noexcept {
  return cJSON_GetObjectItemCaseSensitive(object, key);
}
const char* string(const cJSON* object, const char* key) noexcept {
  const auto* n = field(object, key);
  return cJSON_IsString(n) ? n->valuestring : nullptr;
}
bool equalNumber(const cJSON* object, const char* key, unsigned value) noexcept {
  const auto* n = field(object, key);
  return cJSON_IsNumber(n) && n->valuedouble == value;
}
int hex(char c) noexcept {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}
bool matchesMac(const char* raw, const ShellyChannel& channel) noexcept {
  if (!raw || std::strlen(raw) != 12U)
    return false;
  for (std::size_t i = 0; i < channel.mac.size(); ++i) {
    const int hi = hex(raw[i * 2U]);
    const int lo = hex(raw[i * 2U + 1U]);
    if (hi < 0 || lo < 0 || (hi * 16 + lo) != channel.mac[i])
      return false;
  }
  return true;
}
bool matchesSource(const char* src, const ShellyChannel& channel) noexcept {
  if (!src || std::strncmp(src, "shelly", 6U) != 0)
    return false;
  const char* suffix = std::strrchr(src, '-');
  return suffix && matchesMac(suffix + 1U, channel);
}
// Optional null/missing measurements are unavailable, never fabricated zero.
bool optionalMeter(const cJSON* object, const char* key, ShellyMeterValue& value,
                   bool nonnegative) noexcept {
  const auto* node = field(object, key);
  if (!node || cJSON_IsNull(node))
    return true;
  if (!cJSON_IsNumber(node) || !std::isfinite(node->valuedouble) ||
      std::fabs(node->valuedouble) > std::numeric_limits<float>::max() ||
      (nonnegative && node->valuedouble < 0))
    return false;
  value = {true, static_cast<float>(node->valuedouble)};
  return true;
}
bool optionalNestedMeter(const cJSON* object, const char* key, const char* member,
                         ShellyMeterValue& value, bool nonnegative) noexcept {
  const auto* node = field(object, key);
  return !node || cJSON_IsNull(node) ||
         (uniqueObject(node) && optionalMeter(node, member, value, nonnegative));
}
bool validRequest(const ShellyRpcRequest& r) noexcept {
  if (!r.token || r.token > kShellyRpcMaxToken)
    return false;
  if (isShellyDiscovery(r))
    return true;
  return r.discovery_ip == std::array<std::uint8_t, 4U>{} && validShellyChannel(r.target) &&
         (r.method == ShellyRpcMethod::GetDeviceInfo || r.method == ShellyRpcMethod::GetStatus ||
          (r.method == ShellyRpcMethod::Set && r.target.actuator));
}
} // namespace

bool encodeShellyRpc(const ShellyRpcRequest& r, char* buffer, std::size_t capacity) noexcept {
  if (!buffer || capacity == 0U)
    return false;
  buffer[0] = '\0';
  if (!validRequest(r))
    return false;
  const auto token = static_cast<unsigned long long>(r.token);
  const auto component = static_cast<unsigned>(r.target.component);
  int n = -1;
  switch (r.method) {
  case ShellyRpcMethod::GetDeviceInfo:
    n = std::snprintf(buffer, capacity, "{\"id\":%llu,\"method\":\"Shelly.GetDeviceInfo\"}", token);
    break;
  case ShellyRpcMethod::GetStatus:
    n = std::snprintf(buffer, capacity,
                      "{\"id\":%llu,\"method\":\"Switch.GetStatus\",\"params\":{\"id\":%u}}", token,
                      component);
    break;
  case ShellyRpcMethod::Set:
    n = std::snprintf(buffer, capacity,
                      "{\"id\":%llu,\"method\":\"Switch.Set\",\"params\":{\"id\":%u,\"on\":%s}}",
                      token, component, r.on ? "true" : "false");
    break;
  }
  if (n < 0 || static_cast<std::size_t>(n) >= capacity) {
    buffer[0] = '\0';
    return false;
  }
  return true;
}

bool decodeShellyRpc(const ShellyRpcRequest& r, const char* json, std::size_t size,
                     ShellyRpcResponse& response) noexcept {
  response = {};
  if (!validRequest(r) || !json || size == 0U || size > kShellyRpcMaxBody ||
      std::memchr(json, '\0', size))
    return false;
  // Reject embedded JSON Unicode NUL escapes before cJSON turns them into C strings.
  for (std::size_t i = 0; i + 6U <= size; ++i)
    if (std::memcmp(json + i, "\\u0000", 6U) == 0)
      return false;
  const char* end = nullptr;
  Json root(cJSON_ParseWithLengthOpts(json, size, &end, 0), &cJSON_Delete);
  if (!root || !end || !uniqueObject(root.get()))
    return false;
  while (end < json + size && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
    ++end;
  if (end != json + size)
    return false;
  if (!equalNumber(root.get(), "id", static_cast<unsigned>(r.token)) ||
      (!isShellyDiscovery(r) && !matchesSource(string(root.get(), "src"), r.target)))
    return false;
  const auto* result = field(root.get(), "result");
  if (field(root.get(), "error") || !uniqueObject(result))
    return false;

  ShellyRpcResponse out{};
  out.token = r.token;
  out.method = r.method;
  // Matching source is a protocol claim, not cryptographic device authentication.
  // The trusted identity is established by GetDeviceInfo and must remain pinned
  // by the future network worker for all four calls.
  out.observed = r.target;
  out.observed.actuator = false;
  switch (r.method) {
  case ShellyRpcMethod::GetDeviceInfo:
    if (isShellyDiscovery(r)) {
      const auto* mac = string(result, "mac");
      if (!mac || std::strlen(mac) != 12U)
        return false;
      for (std::size_t i = 0; i < out.observed.mac.size(); ++i) {
        const auto hi = hex(mac[2U * i]), lo = hex(mac[2U * i + 1U]);
        if (hi < 0 || lo < 0)
          return false;
        out.observed.mac[i] = static_cast<std::uint8_t>(hi * 16 + lo);
      }
      out.observed.generation = equalNumber(result, "gen", 3U)   ? 3U
                                : equalNumber(result, "gen", 4U) ? 4U
                                                                 : 0U;
      if (!validShellyChannel(out.observed) ||
          !matchesSource(string(root.get(), "src"), out.observed))
        return false;
    } else if (!matchesMac(string(result, "mac"), r.target) ||
               !equalNumber(result, "gen", r.target.generation))
      return false;
    break;
  case ShellyRpcMethod::GetStatus: {
    const auto* output = field(result, "output");
    if (!equalNumber(result, "id", r.target.component) || !cJSON_IsBool(output))
      return false;
    out.status.channel = out.observed;
    out.status.available = true;
    out.status.output = cJSON_IsTrue(output);
    const auto* power = field(result, "apower");
    if (power && !cJSON_IsNull(power)) {
      if (!cJSON_IsNumber(power) || !std::isfinite(power->valuedouble) ||
          std::fabs(power->valuedouble) > std::numeric_limits<float>::max())
        return false;
      out.status.has_power = true;
      out.status.power_w = static_cast<float>(power->valuedouble);
    }
    if (!optionalMeter(result, "voltage", out.status.voltage_v, true) ||
        !optionalMeter(result, "current", out.status.current_a, true) ||
        !optionalNestedMeter(result, "aenergy", "total", out.status.energy_wh, true) ||
        !optionalNestedMeter(result, "temperature", "tC", out.status.temperature_c, false))
      return false;
    break;
  }
  case ShellyRpcMethod::Set:
    if (!cJSON_IsBool(field(result, "was_on")))
      return false;
    break;
  }
  out.ok = true;
  response = out;
  return true;
}

} // namespace growbox::app::output
