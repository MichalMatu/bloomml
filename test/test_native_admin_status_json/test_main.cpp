#include "climate/runtime/admin/NativeStatusJson.h"

#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace growbox::app::climate_io::runtime::admin;
namespace output = growbox::app::output;

namespace {
void check(bool condition) {
  if (!condition)
    std::abort();
}
void testFullyPopulated(bool print) {
  CycleSnapshot snapshot{};
  snapshot.boot_id = std::numeric_limits<std::uint64_t>::max();
  snapshot.generation = kMaxWireInteger;
  snapshot.captured_ms = kMaxWireInteger;
  auto& e = snapshot.evidence;
  e.process_ran = true;
  e.result.input_sampled = true;
  e.mode = climate::ClimatePolicyMode::MlShadow;
  e.ml_evaluated = true;
  e.supervisor = {true, output::SupervisorMode::MaintenanceLocked, false, false};
  e.input.sensor_timeout_ms = kMaxWireInteger - 1U;
  const climate::MeasuredValue stale{-std::numeric_limits<float>::max(), true, kMaxWireInteger};
  e.input.state.measurements = {stale, stale, stale, stale, stale};
  const float level = std::numeric_limits<float>::min();
  e.input.targets = {stale.value, stale.value, stale.value, false, stale.value};
  e.input.schedule.light_level = level;
  e.input.previous = {level, level, level, level, level, level};
  e.rule_safe = {level, level, level, level, level, level};
  e.ml_safe = e.rule_safe;
  e.execution = {e.rule_safe, climate::ClimateExecutionKnownAll};
  e.arbitration_interventions = std::numeric_limits<std::uint32_t>::max();
  e.safety_interventions = e.arbitration_interventions;
  e.outputs.available = true;
  e.outputs.captured_ms = snapshot.captured_ms;
  e.outputs.count = 7U;
  for (std::size_t i = 0; i < e.outputs.count; ++i) {
    auto& endpoint = e.outputs.entries[i];
    endpoint.endpoint = static_cast<output::OutputEndpointId>(65534U - i);
    endpoint.control_mode = OutputHistoryEntry::ControlMode::Locked;
    endpoint.has_requested = true;
    endpoint.requested_level = level;
    endpoint.requested_source = output::OutputSource::Maintenance;
    endpoint.has_resolved = true;
    endpoint.has_attempt = true;
    endpoint.attempt_source = output::OutputSource::Maintenance;
    endpoint.attempted_ms = snapshot.captured_ms;
    endpoint.transport = {output::TransportStatus::Failed, output::TransportError::InvalidEndpoint};
    endpoint.has_success = true;
    endpoint.successful_source = output::OutputSource::Maintenance;
    endpoint.successful_ms = snapshot.captured_ms - 1U;
    endpoint.physical = {output::PhysicalOutputState::Off, true, snapshot.captured_ms, 1U};
  }
  e.health.wifi = {WifiEvidenceState::Disconnected, snapshot.captured_ms};
  const auto max_counter = std::numeric_limits<std::uint32_t>::max();
  e.health.storage = {true,
                      snapshot.captured_ms,
                      growbox::app::climate_io::storage::Stage27StorageBackendKind::Flash,
                      false,
                      true,
                      snapshot.captured_ms,
                      max_counter,
                      max_counter};
  e.health.profile = {
      true, snapshot.captured_ms, ProfileOrigin::NeutralRam, true, max_counter, true, max_counter,
      false};
  char buffer[8192]{};
  const auto size = encodeNativeStatus(snapshot, buffer, sizeof(buffer));
  check(size > 0U && size == std::strlen(buffer));
  if (print)
    std::puts(buffer);
  std::fprintf(stderr, "FULL_STATUS_JSON_BYTES=%zu\n", size);
  check(encodeNativeStatus(snapshot, buffer, size) == 0U && buffer[0] == '\0');
  check(encodeNativeStatus(snapshot, buffer, size + 1U) == size);
  e.outputs.entries[0].physical.observed_ms = snapshot.captured_ms + 1U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U);
  e.outputs.entries[0].physical.observed_ms = snapshot.captured_ms;
  e.outputs.entries[0].attempt_source = output::OutputSource::None;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U);
}
} // namespace

int main(int argc, char** argv) {
  const bool full = argc == 2 && std::strcmp(argv[1], "--full") == 0;
  testFullyPopulated(full);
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
  if (!full)
    std::puts(buffer);
  check(encodeNativeStatus(snapshot, buffer, size) == 0U && buffer[0] == '\0');
  check(encodeNativeStatus(snapshot, buffer, size + 1U) == size);
  check(std::strstr(buffer, "\"local_clock\"") == nullptr);
  e.outputs.entries[0].rf_slot = 1U;
  e.outputs.entries[0].rf_role = output::OutputEndpointRole::ExhaustFan;
  e.outputs.entries[0].rf_min_on_ms = 30000U;
  e.outputs.entries[0].rf_min_off_ms = 30000U;
  e.outputs.entries[0].control_mode = OutputHistoryEntry::ControlMode::Locked;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(
      std::strstr(
          buffer,
          R"("rf_binding":{"slot":1,"role":"exhaust_fan","min_on_ms":30000,"min_off_ms":30000})") !=
      nullptr);
  e.outputs.entries[0].rf_slot = 4U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U);
  e.outputs.entries[0].rf_slot = 1U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(std::strstr(buffer, R"("owner_mode":{"mode":"locked","manual_requested":null})") !=
        nullptr);
  e.supervisor = {true, output::SupervisorMode::Automatic, true, true};
  e.outputs.entries[0].control_mode = OutputHistoryEntry::ControlMode::Manual;
  e.outputs.entries[0].manual_requested = output::BinaryOutputState::On;
  e.outputs.entries[1].control_mode = OutputHistoryEntry::ControlMode::Auto;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(std::strstr(buffer, R"("owner_mode":{"mode":"manual","manual_requested":"on"})") !=
        nullptr);
  check(std::strstr(buffer, R"("owner_mode":{"mode":"auto","manual_requested":null})") != nullptr);
  check(std::strstr(buffer, R"("physical_observation":null)") != nullptr);
  e.supervisor = {true, output::SupervisorMode::BootLocked, false, false};
  e.outputs.entries[0].control_mode = OutputHistoryEntry::ControlMode::Locked;
  e.outputs.entries[1].control_mode = OutputHistoryEntry::ControlMode::Locked;
  e.local_clock_visible = true;
  e.rtc = {true, 1796588733U};
  e.last_ntp_sync_unix_s = 1796588730U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(std::strstr(buffer, "\"local_clock\":{\"valid\":true,\"unix_time_s\":1796588733,\"last_ntp_"
                            "sync_unix_s\":1796588730}") != nullptr);
  e.rtc = {};
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(std::strstr(buffer, "\"local_clock\":{\"valid\":false,\"unix_time_s\":null,\"last_ntp_sync_"
                            "unix_s\":1796588730}") != nullptr);
  e.last_ntp_sync_unix_s = 0U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) > 0U);
  check(std::strstr(buffer, "\"last_ntp_sync_unix_s\":null") != nullptr);
  e.rtc = {true, 0U};
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U && buffer[0] == '\0');
  e.rtc = {};
  e.last_ntp_sync_unix_s = 1U;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U && buffer[0] == '\0');
  e.last_ntp_sync_unix_s = 0U;
  e.outputs.entries[1].endpoint = e.outputs.entries[0].endpoint;
  check(encodeNativeStatus(snapshot, buffer, sizeof(buffer)) == 0U);
}
