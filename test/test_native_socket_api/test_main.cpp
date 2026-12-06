#include "climate/runtime/admin/ShellySocketInventory.h"
#include "climate/runtime/admin/SocketApi.h"
#include "climate/runtime/admin/SocketHttpMailbox.h"

#include <cassert>
#include <cstring>

namespace a = growbox::app::climate_io::runtime::admin;
namespace o = growbox::app::output;

int main() {
  using Result = a::SocketApiResult;
  using Physical = o::PhysicalOutputState;
  {
    namespace r = growbox::app::climate_io::runtime;
    r::ShellyCommissioningConfig config{};
    a::SocketApi inventory;
    std::array<char, a::SocketApi::kResponseBytes> snapshot{};
    assert(!a::populateShellySockets(inventory, config) && inventory.empty());
    config.targets.count = 2U;
    config.targets.locations[0].ipv4 = {192U, 168U, 1U, 10U};
    config.targets.locations[0].channel.mac = {2U, 2U, 3U, 4U, 5U, 6U};
    config.targets.locations[0].channel.generation = 4U;
    config.targets.locations[0].channel.component = 0U;
    config.targets.locations[0].channel.actuator = true;
    config.targets.locations[1] = config.targets.locations[0];
    config.targets.locations[1].channel.component = 1U;
    config.targets.locations[1].channel.actuator = false;
    config.endpoints[0] = 100U;
    config.endpoints[1] = 101U;
    assert(config.valid() && a::populateShellySockets(inventory, config));
    assert(!a::populateShellySockets(inventory, config));
    assert(inventory.encode(snapshot.data(), snapshot.size()));
    assert(std::strstr(snapshot.data(), "\"id\":\"shelly-100\""));
    assert(!std::strstr(snapshot.data(), "shelly-101"));
    assert(std::strstr(snapshot.data(), "\"switch_ready\":false"));
    assert(!std::strstr(snapshot.data(), "192.168"));
  }
  a::SocketApi api;
  std::array<char, a::SocketApi::kResponseBytes> json{};
  auto handle = [&](std::string_view method, std::string_view body = {}) {
    return api.handle(method, body, json.data(), json.size());
  };
  assert(!api.takeRefresh());
  assert(handle("GET") == Result::Ok && std::strcmp(json.data(), "{\"sockets\":[]}") == 0);
  assert(api.takeRefresh() && !api.takeRefresh());
  assert(api.add(1U, "rf433-1", a::SocketTransport::Rf433));
  for (unsigned i = 0U; i < 6U; ++i) {
    const std::string_view ids[]{"shelly-1", "shelly-2", "shelly-3",
                                 "shelly-4", "shelly-5", "shelly-6"};
    assert(api.add(static_cast<o::OutputEndpointId>(10U + i), ids[i], a::SocketTransport::Shelly));
  }
  assert(!api.add(17U, "shelly-1", a::SocketTransport::Shelly));
  assert(!api.add(10U, "duplicate", a::SocketTransport::Rf433));
  assert(api.add(2U, "rf433-2", a::SocketTransport::Rf433));
  assert(api.add(3U, "rf433-3", a::SocketTransport::Rf433));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"on"})") == Result::NotReady);
  api.projectReadOnlyShellyRelays([](auto) { return Physical::Off; });
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(!std::strstr(json.data(), "\"switch_ready\":true"));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"on"})") == Result::NotReady);
  api.projectReadOnlyShellyRelays([](auto) { return Physical::Unknown; });
  assert(handle("GET") == Result::Ok);
  assert(!std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(api.setReady(15U, true));
  api.projectShellyRelays([](auto) { return Physical::Off; });
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(handle("POST", R"({"id":"shelly-6","action":"rename","name":"Fan"})") == Result::Ok);
  assert(std::strstr(json.data(), "\"name\":\"Fan\""));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"on"})") == Result::Accepted);
  assert(std::strstr(json.data(), "\"operation\":\"pending\""));
  api.projectShellyRelays([](auto) { return Physical::Off; });
  assert(handle("GET") == Result::Ok);
  assert(!std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"off"})") == Result::Busy);
  a::SocketRequest request{};
  assert(api.take(request) && request.endpoint == 15U && request.state == o::BinaryOutputState::On);
  a::SocketRequest other{};
  assert(!api.take(other));
  other = request;
  ++other.sequence;
  assert(api.authorized(request) && !api.authorized(other));
  assert(!api.complete(other, true, Physical::On));
  assert(api.complete(request, true, Physical::On));
  assert(!api.authorized(request));
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"reported_state\":\"on\""));
  assert(std::strstr(json.data(), "\"operation\":\"completed\""));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"off"})") == Result::Accepted);
  assert(api.take(request));
  assert(api.complete(request, true, Physical::On)); // mismatched readback is failure
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"operation\":\"failed\""));
  assert(!std::strstr(json.data(), "\"reported_state\":\"on\""));

  assert(api.setReady(1U, true));
  assert(!api.reportRelay(1U, Physical::On));
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"on"})") == Result::Accepted);
  assert(api.take(request) && request.endpoint == 1U);
  assert(api.complete(request, true, Physical::Unknown, a::SocketSignal::Sent));
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"signal\":\"sent\""));
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"off"})") == Result::Accepted);
  assert(api.take(request));
  assert(api.complete(request, true, Physical::Unknown, a::SocketSignal::Observed));
  assert(handle("GET") == Result::Ok);
  assert(std::strstr(json.data(), "\"signal\":\"observed\""));
  assert(!std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"on","state":"off"})") ==
         Result::Invalid);
  assert(handle("POST", R"({"id":"rf433-1","action":"rename","name":"a\u0000b"})") ==
         Result::Invalid);
  assert(handle("POST", R"({"id":"unknown","action":"set","state":"on"})") == Result::Invalid);
  assert(handle("POST", R"({"id":"rf433-1","action":"rename","name":"a\"b"})") == Result::Ok);
  assert(std::strstr(json.data(), "\"name\":\"a\\\"b\""));
  assert(!api.take(request));
  // Readiness loss must revoke a queued request before dispatch, and a
  // dispatched request must drain without claiming success after recovery.
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"on"})") == Result::Accepted);
  assert(api.setReady(1U, false));
  assert(api.setReady(1U, true));
  assert(!api.take(request));
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"on"})") == Result::Accepted);
  assert(api.take(request));
  assert(api.setReady(1U, false));
  assert(api.setReady(1U, true));
  assert(handle("POST", R"({"id":"rf433-1","action":"set","state":"off"})") == Result::Busy);
  assert(api.complete(request, true, Physical::Unknown, a::SocketSignal::Sent));
  assert(handle("GET") == Result::Ok);
  assert(!std::strstr(json.data(), "\"signal\":\"sent\""));
  assert(std::strstr(json.data(), "\"operation\":\"failed\""));
  assert(handle("POST", R"({"id":"shelly-6","action":"set","state":"on"})") == Result::Accepted);
  assert(api.take(request));
  assert(api.authorized(request));
  assert(api.setReady(15U, false));
  assert(!api.authorized(request));
  assert(api.setReady(15U, true));
  assert(!api.authorized(request));
  assert(api.complete(request, true, Physical::On));
  assert(handle("GET") == Result::Ok);
  assert(!std::strstr(json.data(), "\"reported_state\":\"on\""));
  a::SocketHttpResponseBuffer mailbox_response{};
  a::SocketHttpMailbox mailbox(mailbox_response);
  Result result = Result::Invalid;
  constexpr auto set = R"({"id":"rf433-1","action":"set","state":"off"})";
  assert(mailbox.submit(true, set, 1U, 100U, 200U));
  assert(!mailbox.submit(false, {}, 1U, 100U, 200U));
  assert(mailbox.cancelQueued());
  assert(!mailbox.service(api, 1U, 101U) && !api.take(request));
  assert(mailbox.submit(true, set, 1U, 100U, 200U));
  assert(mailbox.service(api, 2U, 101U));
  assert(mailbox.collect(2U, 102U, json.data(), json.size(), result) ==
         a::SocketHttpResult::Rejected);
  assert(!api.take(request));
  assert(mailbox.submit(true, set, 2U, 100U, 200U));
  assert(mailbox.service(api, 2U, 200U));
  assert(mailbox.collect(2U, 200U, json.data(), json.size(), result) ==
         a::SocketHttpResult::Rejected);
  assert(!api.take(request));
  assert(mailbox.submit(true, set, 2U, 201U, 300U));
  assert(mailbox.service(api, 2U, 202U));
  assert(!mailbox.cancelQueued());
  assert(mailbox.collect(2U, 203U, json.data(), json.size(), result) == a::SocketHttpResult::Ready);
  assert(result == Result::Accepted && api.take(request));
  assert(api.complete(request, true, Physical::Unknown, a::SocketSignal::Sent));
  assert(mailbox.submit(false, {}, 2U, 204U, 300U));
  assert(mailbox.service(api, 2U, 205U));
  assert(mailbox.collect(3U, 206U, json.data(), json.size(), result) ==
         a::SocketHttpResult::Rejected);
  assert(mailbox.submit(false, {}, 3U, 207U, 300U));
  assert(mailbox.service(api, 3U, 208U));
  assert(mailbox.collect(3U, 209U, json.data(), json.size(), result) == a::SocketHttpResult::Ready);
  assert(result == Result::Ok);
  assert(mailbox.submit(false, {}, 3U, 210U, 300U));
  assert(!mailbox.discardDone());
  assert(mailbox.service(api, 3U, 211U));
  assert(mailbox.discardDone());
  assert(mailbox.submit(false, {}, 3U, 212U, 300U));
  assert(mailbox.cancelQueued());
  char small[4]{};
  assert(api.encode(small, sizeof(small)) == 0U && small[0] == '\0');
}
