#include "climate/runtime/admin/ServerOwner.h"

#include <cstdlib>

using namespace growbox::app::climate_io::runtime;
using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}

struct FakeBackend {
  WifiReadinessState& wifi;
  bool& enabled;
  ServerStartResult outcome = ServerStartResult::Started;
  bool stop_success = true;
  bool change_network = false;
  bool disable_during_start = false;
  unsigned starts = 0U;
  unsigned stops = 0U;

  ServerStartResult start() noexcept {
    ++starts;
    if (change_network) {
      wifi.observe(false);
      wifi.observe(true);
    }
    if (disable_during_start)
      enabled = false;
    return outcome;
  }

  bool stop() noexcept {
    ++stops;
    return stop_success;
  }
};

void testOwner() {
  WifiReadinessState wifi;
  bool enabled = false;
  ServerOwner owner;
  FakeBackend backend{wifi, enabled};
  const auto read = [&] { return wifi.read(); };
  const auto enable = [&] { return enabled; };
  const auto service = [&] { owner.service(enable, read, backend); };
  const auto health = [&] { return owner.healthGate().classify(read, "GET", "/healthz"); };

  wifi.observe(true);
  service();
  check(backend.starts == 0U && health() == HealthRoute::Reject);
  enabled = true;
  backend.change_network = true;
  service();
  check(backend.starts == 1U && health() == HealthRoute::Reject);
  service();
  check(backend.stops == 1U && health() == HealthRoute::Reject);
  backend.change_network = false;
  service();
  check(backend.starts == 2U && health() == HealthRoute::Liveness);
  enabled = false;
  backend.stop_success = false;
  service();
  check(backend.stops == 2U && health() == HealthRoute::Reject);
  service();
  check(backend.stops == 2U);
  owner.retry();
  backend.stop_success = true;
  service();
  check(backend.stops == 3U && owner.phase() == ServerPhase::Disabled);
  enabled = true;
  backend.disable_during_start = true;
  service();
  check(backend.starts == 3U && health() == HealthRoute::Reject);
  service();
  check(backend.stops == 4U && owner.phase() == ServerPhase::Disabled);
}

void testStartFailure() {
  WifiReadinessState wifi;
  bool enabled = true;
  ServerOwner owner;
  FakeBackend backend{wifi, enabled};
  backend.outcome = ServerStartResult::Uncertain;
  wifi.observe(true);
  const auto read = [&] { return wifi.read(); };
  const auto enable = [&] { return enabled; };
  owner.service(enable, read, backend);
  check(backend.starts == 1U && owner.phase() == ServerPhase::Failed);
  owner.service(enable, read, backend);
  check(backend.stops == 1U);
  owner.service(enable, read, backend);
  check(backend.starts == 1U);
}
} // namespace

int main() {
  testOwner();
  testStartFailure();
}
