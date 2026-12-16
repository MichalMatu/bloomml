#include "climate/runtime/admin/ServerOwner.h"

#include <cstdlib>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}

struct Backend {
  ServerStartResult result = ServerStartResult::Started;
  bool stop_ok = true;
  unsigned starts{}, stops{};
  ServerStartResult start() noexcept {
    ++starts;
    return result;
  }
  bool stop() noexcept {
    ++stops;
    return stop_ok;
  }
};

void testLifecycle() {
  ServerOwner server;
  Backend backend;
  bool enabled = false;
  growbox::app::climate_io::runtime::WifiReadiness station{};
  const auto read = [&] { return station; };
  const auto service = [&] { server.service([&] { return enabled; }, read, backend); };
  const auto admitted = [&] { return server.admission(read); };
  check(server.phase() == ServerPhase::Disabled);
  enabled = true;
  station.generation = 1U;
  service();
  check(server.phase() == ServerPhase::Stopped && backend.starts == 0U);
  station.ready = true;
  backend.result = ServerStartResult::Absent;
  service();
  check(server.phase() == ServerPhase::Failed && !admitted() && backend.starts == 1U);
  service();
  check(backend.starts == 1U);
  server.retry();
  backend.result = ServerStartResult::Started;
  service();
  const auto first = admitted();
  check(first && backend.starts == 2U);
  station.generation = 3U;
  service();
  check(!admitted() && backend.stops == 1U);
  service();
  check(admitted() > first && backend.starts == 3U);
  station.generation = 2U;
  backend.stop_ok = false;
  service();
  check(!admitted() && server.phase() == ServerPhase::Failed && backend.stops == 2U);
  service();
  check(backend.stops == 2U);
  enabled = false;
  server.retry();
  backend.stop_ok = true;
  service();
  check(server.phase() == ServerPhase::Disabled && backend.stops == 3U);
}

} // namespace

int main() {
  testLifecycle();
}
