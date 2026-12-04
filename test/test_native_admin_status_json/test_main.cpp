#include "climate/runtime/admin/NativeStatusJson.h"

#include <cstdio>
#include <cstdlib>

using namespace growbox::app::climate_io::runtime::admin;
namespace output = growbox::app::output;

namespace {
void check(bool condition) {
  if (!condition)
    std::abort();
}
} // namespace

int main() {
  CycleSnapshot snapshot{};
  snapshot.boot_id = 1U;
  snapshot.generation = 1U;
  snapshot.captured_ms = 1000U;
  auto& e = snapshot.evidence;
  e.process_ran = true;
  e.result.io_status = climate::ClimateLoopIoStatus::InputUnavailable;
  e.supervisor = {true, output::SupervisorMode::BootLocked, false, false};
  e.outputs.available = true;
  e.outputs.captured_ms = 1000U;
  e.outputs.count = 7U;
  for (std::size_t i = 0; i < e.outputs.count; ++i) {
    auto& endpoint = e.outputs.entries[i];
    endpoint.endpoint = static_cast<output::OutputEndpointId>(i + 1U);
    endpoint.has_success = true;
    endpoint.restored = true;
  }
  e.outputs.entries[0].has_attempt = true;
  e.outputs.entries[0].attempt_source = output::OutputSource::Climate;
  e.outputs.entries[0].attempted_ms = 999U;
  e.outputs.entries[0].transport = {output::TransportStatus::Failed, output::TransportError::Busy};
  e.health.wifi = projectWifi(true, true, 1000U);
  char buffer[8192]{};
  const auto size = encodeNativeStatus(snapshot, buffer, sizeof(buffer));
  check(size > 0U && size == std::strlen(buffer));
  std::puts(buffer);
  check(encodeNativeStatus(snapshot, buffer, size) == 0U && buffer[0] == '\0');
  check(encodeNativeStatus(snapshot, buffer, size + 1U) == size);
  e.outputs.entries[1].endpoint = e.outputs.entries[0].endpoint;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U);
}
