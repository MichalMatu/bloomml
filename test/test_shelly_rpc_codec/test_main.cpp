#include "climate/output/transport/ShellyRpcCodec.h"

#include <cassert>
#include <cstring>
#include <string>

namespace o = growbox::app::output;

int main() {
  o::ShellyRpcRequest r{
      17U, o::ShellyRpcMethod::GetDeviceInfo, {{2U, 2U, 3U, 4U, 5U, 6U}, 4U, 3U, true}, false};
  char body[256]{};
  assert(o::encodeShellyRpc(r, body, sizeof(body)));
  assert(std::strcmp(body, R"({"id":17,"method":"Shelly.GetDeviceInfo"})") == 0);
  o::ShellyRpcResponse response{};
  const auto decode = [&](const std::string& s) {
    return o::decodeShellyRpc(r, s.data(), s.size(), response);
  };
  const std::string prefix = R"({"id":17,"src":"shellypstripg4-020203040506","result":)";
  assert(decode(prefix + R"({"mac":"020203040506","gen":4}})"));
  assert(response.ok && response.token == 17U);
  assert(!decode(
      R"({"id":"17","src":"shellypstripg4-020203040506","result":{"mac":"020203040506","gen":4}})"));
  assert(!decode(
      R"({"id":17.5,"src":"shellypstripg4-020203040506","result":{"mac":"020203040506","gen":4}})"));
  assert(!decode(
      R"({"id":true,"src":"shellypstripg4-020203040506","result":{"mac":"020203040506","gen":4}})"));
  assert(!decode(
      R"({"id":17,"id":17,"src":"shellypstripg4-020203040506","result":{"mac":"020203040506","gen":4}})"));
  r.token = o::kShellyRpcMaxToken;
  assert(o::encodeShellyRpc(r, body, sizeof(body)));
  assert(decode(
      R"({"id":2147483647,"src":"shellypstripg4-020203040506","result":{"mac":"020203040506","gen":4}})"));
  ++r.token;
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
  r.token = 0U;
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
  r.token = 17U;

  assert(!decode(prefix + R"({"mac":"020203040507","gen":4}})"));
  assert(!decode(prefix + R"({"mac":"020203040506","gen":3}})"));
  assert(!decode(prefix + R"({"mac":"020203040506","gen":4,"gen":4}})"));
  assert(!decode(prefix + R"({"mac":"020203040506","gen":4}} extra)"));
  assert(!decode(prefix + R"({"mac":"020203040506\u0000","gen":4}})"));
  r.method = o::ShellyRpcMethod::GetStatus;
  assert(o::encodeShellyRpc(r, body, sizeof(body)));
  assert(std::strcmp(body, R"({"id":17,"method":"Switch.GetStatus","params":{"id":3}})") == 0);
  assert(decode(prefix + R"({"id":3,"output":true,"apower":2.5,"voltage":230}})"));
  assert(response.status.available && response.status.output && response.status.has_power);
  assert(response.status.power_w == 2.5F);
  assert(response.status.voltage_v.available && response.status.voltage_v.value == 230.0F);
  assert(!response.status.current_a.available && !response.status.energy_wh.available &&
         !response.status.temperature_c.available);
  assert(decode(
      prefix +
      R"({"id":3,"output":true,"apower":0,"voltage":245.5,"current":0,"aenergy":{"total":151},"temperature":{"tC":41.5}}})"));
  assert(response.status.current_a.available && response.status.current_a.value == 0.0F);
  assert(response.status.energy_wh.available && response.status.energy_wh.value == 151.0F);
  assert(response.status.temperature_c.available && response.status.temperature_c.value == 41.5F);
  assert(decode(
      prefix +
      R"({"id":3,"output":false,"voltage":null,"aenergy":null,"temperature":{"tC":null}}})"));
  assert(!response.status.voltage_v.available && !response.status.energy_wh.available &&
         !response.status.temperature_c.available);
  assert(!decode(prefix + R"({"id":3,"output":true,"current":-1}})"));
  assert(!decode(prefix + R"({"id":3,"output":true,"voltage":"230"}})"));
  assert(!decode(prefix + R"({"id":3,"output":true,"aenergy":{"total":1,"total":2}}})"));
  assert(!decode(prefix + R"({"id":3,"output":true,"temperature":[]}})"));
  assert(!decode(prefix + R"({"id":2,"output":true}})"));
  assert(!decode(prefix + R"({"id":3,"output":1}})"));
  assert(!decode(prefix + R"({"id":3,"output":true,"apower":"5"}})"));
  assert(
      !decode(R"({"id":16,"src":"shellypstripg4-020203040506","result":{"id":3,"output":true}})"));
  assert(
      !decode(R"({"id":17,"src":"shellypstripg4-020203040507","result":{"id":3,"output":true}})"));
  r.method = o::ShellyRpcMethod::Set;
  r.on = true;
  assert(o::encodeShellyRpc(r, body, sizeof(body)));
  assert(std::strcmp(body, R"({"id":17,"method":"Switch.Set","params":{"id":3,"on":true}})") == 0);
  assert(decode(prefix + R"({"was_on":false}})"));
  assert(!response.status.available);
  assert(!decode(prefix + R"({"was_on":false},"error":{"code":-1}})"));
  assert(!decode(prefix + R"({}})"));
  r.target.actuator = false;
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
  r.target.actuator = true;
  assert(!o::encodeShellyRpc(r, body, 8U) && body[0] == '\0');
  // Discovery must be read-only and independently validate source, MAC and generation.
  r = {};
  r.token = 17U;
  r.method = o::ShellyRpcMethod::GetDeviceInfo;
  r.discovery_ip = {192U, 168U, 1U, 20U};
  r.target.component = 3U;
  assert(o::encodeShellyRpc(r, body, sizeof(body)));
  assert(decode(prefix + R"({"mac":"020203040506","gen":4}})"));
  assert(response.ok && !response.observed.actuator && response.observed.component == 3U);
  assert(response.observed.mac[0] == 2U && response.observed.generation == 4U);
  assert(!decode(prefix + R"({"mac":"020203040507","gen":4}})"));
  assert(!decode(prefix + R"({"mac":"020203040506","gen":3}})"));
  assert(!decode(prefix + R"({"mac":"020203040506","gen":2}})"));
  r.method = o::ShellyRpcMethod::Set;
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
  r.method = o::ShellyRpcMethod::GetStatus;
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
  r.method = o::ShellyRpcMethod::GetDeviceInfo;
  r.discovery_ip = {8U, 8U, 8U, 8U};
  assert(!o::encodeShellyRpc(r, body, sizeof(body)));
}
