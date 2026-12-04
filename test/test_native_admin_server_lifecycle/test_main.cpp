#include "climate/runtime/admin/ServerLifecycle.h"

#include <cstdlib>
#include <initializer_list>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}

void testLifecycle() {
  ServerLifecycle server;
  check(server.phase() == ServerPhase::Disabled);
  server.observe(true, false, 1U);
  check(server.phase() == ServerPhase::Stopped);
  check(server.nextOperation().action == ServerAction::None);
  server.observe(true, true, 1U);
  auto start = server.nextOperation();
  check(start.action == ServerAction::Start && !server.admitted());
  check(server.nextOperation().action == ServerAction::None);
  check(!server.complete({ServerAction::Start, start.token + 1U}, true));
  check(server.complete(start, true) && server.admitted());
  server.observe(true, false, 1U);
  check(!server.admitted());
  auto stop = server.nextOperation();
  check(stop.action == ServerAction::Stop);
  check(server.complete(stop, true));
  check(server.phase() == ServerPhase::Stopped);
  server.observe(false, false, 1U);
  check(server.phase() == ServerPhase::Disabled);
}

void testLateStart() {
  ServerLifecycle server;
  server.observe(true, true, 1U);
  auto start = server.nextOperation();
  server.observe(true, false, 1U);
  server.observe(true, true, 1U);
  check(server.complete(start, true) && !server.admitted());
  auto stop = server.nextOperation();
  check(stop.action == ServerAction::Stop);
  check(server.complete(stop, true));
  auto next = server.nextOperation();
  check(next.action == ServerAction::Start && next.token != start.token);
  check(!server.complete(start, true));
  check(server.complete(next, true) && server.admitted());
}

void testFailures() {
  ServerLifecycle server;
  server.observe(true, true, 1U);
  auto start = server.nextOperation();
  check(server.complete(start, false, true));
  check(server.phase() == ServerPhase::Failed && !server.admitted());
  check(server.nextOperation().action == ServerAction::None);
  server.retry();
  start = server.nextOperation();
  check(start.action == ServerAction::Start);
  check(server.complete(start, false));
  auto stop = server.nextOperation();
  check(stop.action == ServerAction::Stop);
  check(server.complete(stop, false));
  check(!server.admitted() && server.phase() == ServerPhase::Failed);
  check(server.nextOperation().action == ServerAction::None);
  server.retry();
  stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  check(server.nextOperation().action == ServerAction::Start);
}

void testDisabledStopFailure() {
  ServerLifecycle server;
  server.observe(true, true, 1U);
  auto start = server.nextOperation();
  check(server.complete(start, true));
  server.observe(false, false, 1U);
  auto stop = server.nextOperation();
  check(server.complete(stop, false));
  check(!server.admitted() && server.nextOperation().action == ServerAction::None);
  server.retry();
  stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  check(server.phase() == ServerPhase::Disabled);
  check(server.nextOperation().action == ServerAction::None);
}

void testMissedDisconnect() {
  ServerLifecycle server;
  server.observe(true, true, 1U);
  auto start = server.nextOperation();
  server.observe(true, true, 3U);
  check(server.complete(start, true) && !server.admitted());
  auto stop = server.nextOperation();
  check(stop.action == ServerAction::Stop && server.complete(stop, true));
  start = server.nextOperation();
  check(start.action == ServerAction::Start && server.complete(start, true));
  check(server.admitted());
  server.observe(true, true, 2U);
  check(!server.admitted());
  stop = server.nextOperation();
  check(stop.action == ServerAction::Stop);
}

void testRoutes() {
  check(classifyHealthRoute(true, "GET", "/healthz") == HealthRoute::Liveness);
  check(classifyHealthRoute(false, "GET", "/healthz") == HealthRoute::Reject);
  for (auto target : {"/", "/healthz?", "/healthz/", "/%68ealthz", "/../healthz", "/api/v1/status"})
    check(classifyHealthRoute(true, "GET", target) == HealthRoute::Reject);
  for (auto method : {"POST", "HEAD", "OPTIONS", "get"})
    check(classifyHealthRoute(true, method, "/healthz") == HealthRoute::Reject);
}
} // namespace

int main() {
  testLifecycle();
  testLateStart();
  testFailures();
  testDisabledStopFailure();
  testMissedDisconnect();
  testRoutes();
}
