#include "climate/runtime/admin/HealthRequestGate.h"

#include <cstdlib>

using namespace growbox::app::climate_io::runtime;
using namespace growbox::app::climate_io::runtime::admin;

namespace {
bool trusted = true;
bool readTrust() noexcept {
  return trusted;
}
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  WifiReadinessState wifi;
  ServerLifecycle server;
  HealthRequestGate gate(readTrust);
  const auto read = [&] { return wifi.read(); };
  const auto health = [&] { return gate.classify(read, "GET", "/healthz"); };
  check(health() == HealthRoute::Reject);
  wifi.observe(true);
  server.observe(true, true, wifi.read().generation);
  auto start = server.nextOperation();
  gate.publish(server);
  check(health() == HealthRoute::Reject);
  check(server.complete(start, true));
  gate.publish(server);
  check(health() == HealthRoute::Liveness);
  const auto first = gate.admission(read);
  check(first != 0U);
  trusted = false;
  check(gate.admission(read) == 0U);
  trusted = true;
  check(gate.admission([&] {
    trusted = false;
    return wifi.read();
  }) == 0U);
  // This fixture resets trust only to exercise the existing lifecycle.
  // Production trust loss must remain latched until observed by the owner.
  trusted = true;
  check(gate.classify(read, "GET", "/api/v1/status") == HealthRoute::Reject);
  wifi.observe(false);
  check(health() == HealthRoute::Reject);
  wifi.observe(true);
  check(health() == HealthRoute::Reject);
  server.observe(true, true, wifi.read().generation);
  gate.publish(server);
  auto stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  start = server.nextOperation();
  check(start.action == ServerAction::Start && server.complete(start, true));
  gate.publish(server);
  check(health() == HealthRoute::Liveness);
  const auto second = gate.admission(read);
  check(second > first);
  const auto station = wifi.read().generation;
  server.observe(false, true, station);
  gate.publish(server);
  check(gate.admission(read) == 0U);
  stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  server.observe(true, true, station);
  start = server.nextOperation();
  check(start.action == ServerAction::Start && server.complete(start, true));
  gate.publish(server);
  check(gate.admission(read) > second);
  check(gate.admission([&] {
    server.observe(false, true, station);
    gate.publish(server);
    stop = server.nextOperation();
    check(stop.action == ServerAction::Stop && server.complete(stop, true));
    server.observe(true, true, station);
    start = server.nextOperation();
    check(start.action == ServerAction::Start && server.complete(start, true));
    gate.publish(server);
    return wifi.read();
  }) == 0U);
  check(gate.admission(read) != 0U);
  check(gate.classify(
            [&] {
              gate.revoke();
              return wifi.read();
            },
            "GET", "/healthz") == HealthRoute::Reject);
  check(health() == HealthRoute::Reject);

  const std::array<std::uint8_t, 4U> first_ip{192U, 168U, 1U, 20U};
  const std::array<std::uint8_t, 4U> other_ip{192U, 168U, 1U, 21U};
  wifi.observe(true, first_ip);
  server.observe(true, true, wifi.read().generation);
  stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  start = server.nextOperation();
  check(start.action == ServerAction::Start && server.complete(start, true));
  gate.publish(server);
  check(gate.admission(read) != 0U);
  wifi.observe(true, other_ip);
  check(gate.admission(read) == 0U);
}
