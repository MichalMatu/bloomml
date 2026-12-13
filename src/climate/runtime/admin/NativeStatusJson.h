#pragma once

#include "climate/runtime/admin/StatusCycleJson.h"

namespace growbox::app::climate_io::runtime::admin {

inline const char* supervisorName(output::SupervisorMode value) noexcept {
  switch (value) {
  case output::SupervisorMode::BootLocked:
    return "boot_locked";
  case output::SupervisorMode::Arming:
    return "arming";
  case output::SupervisorMode::Automatic:
    return "automatic";
  case output::SupervisorMode::Recovering:
    return "recovering";
  case output::SupervisorMode::Disabled:
    return "disabled";
  case output::SupervisorMode::FaultLocked:
    return "fault_locked";
  case output::SupervisorMode::MaintenanceLocked:
    return "maintenance_locked";
  }
  return nullptr;
}

inline const char* sourceName(output::OutputSource value) noexcept {
  switch (value) {
  case output::OutputSource::None:
    return nullptr;
  case output::OutputSource::Climate:
    return "climate";
  case output::OutputSource::Schedule:
    return "schedule";
  case output::OutputSource::Manual:
    return "manual";
  case output::OutputSource::Safety:
    return "safety";
  case output::OutputSource::Lifecycle:
    return "lifecycle";
  case output::OutputSource::Maintenance:
    return "maintenance";
  }
  return nullptr;
}

inline const char* binaryName(output::BinaryOutputState value) noexcept {
  switch (value) {
  case output::BinaryOutputState::Off:
    return "off";
  case output::BinaryOutputState::On:
    return "on";
  }
  return nullptr;
}

inline const char* transportName(output::TransportStatus value) noexcept {
  switch (value) {
  case output::TransportStatus::NotAttempted:
    return "not_attempted";
  case output::TransportStatus::Completed:
    return "completed";
  case output::TransportStatus::Failed:
    return "failed";
  }
  return nullptr;
}

inline const char* transportErrorName(output::TransportError value) noexcept {
  switch (value) {
  case output::TransportError::None:
    return "none";
  case output::TransportError::InvalidEndpoint:
    return "invalid_endpoint";
  case output::TransportError::InvalidCommand:
    return "invalid_command";
  case output::TransportError::Unavailable:
    return "unavailable";
  case output::TransportError::Busy:
    return "busy";
  case output::TransportError::IoFailure:
    return "io_failure";
  }
  return nullptr;
}

inline const char* physicalName(output::PhysicalOutputState value) noexcept {
  switch (value) {
  case output::PhysicalOutputState::Unknown:
    return nullptr;
  case output::PhysicalOutputState::Off:
    return "off";
  case output::PhysicalOutputState::On:
    return "on";
  }
  return nullptr;
}

inline const char* wifiName(WifiEvidenceState value) noexcept {
  switch (value) {
  case WifiEvidenceState::Unknown:
    return "unknown";
  case WifiEvidenceState::Disconnected:
    return "disconnected";
  case WifiEvidenceState::IpReady:
    return "ip_ready";
  }
  return nullptr;
}

inline const char* profileName(ProfileOrigin value) noexcept {
  switch (value) {
  case ProfileOrigin::Unknown:
    return "unknown";
  case ProfileOrigin::BuiltinMint:
    return "builtin_mint";
  case ProfileOrigin::OperatorV2:
    return "operator_v2";
  }
  return nullptr;
}

inline const char* storageName(storage::Stage27StorageBackendKind value) noexcept {
  switch (value) {
  case storage::Stage27StorageBackendKind::None:
    return "none";
  case storage::Stage27StorageBackendKind::Sd:
    return "sd";
  case storage::Stage27StorageBackendKind::Flash:
    return "flash";
  }
  return nullptr;
}

inline void writeSupervisor(StatusJsonWriter& w, const SupervisorEvidence& s) noexcept {
  if (!s.available || (s.output_ready && !s.transport_available)) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("mode");
  w.token(supervisorName(s.mode));
  w.raw(",");
  w.key("transport_available");
  w.boolean(s.transport_available);
  w.raw(",");
  w.key("output_ready");
  w.boolean(s.output_ready);
  w.raw("}");
}

inline void writeRequested(StatusJsonWriter& w, const OutputHistoryEntry& e) noexcept {
  if (!e.has_requested) {
    w.null();
    return;
  }
  w.raw("{");
  w.key("level");
  w.level(e.requested_level);
  w.raw(",");
  w.key("source");
  w.token(sourceName(e.requested_source));
  w.raw("}");
}

inline void writeAttemptCommand(StatusJsonWriter& w, const OutputHistoryEntry& e) noexcept {
  w.raw("{");
  w.key("state");
  w.token(binaryName(e.attempted_state));
  w.raw(",");
  w.key("source");
  w.token(sourceName(e.attempt_source));
  w.raw(",");
  w.key("at_ms");
  w.integer(e.attempted_ms);
  w.raw("}");
}

inline void writeAttempt(StatusJsonWriter& w, const OutputHistoryEntry& e,
                         std::uint64_t captured_ms) noexcept {
  if (!e.has_attempt) {
    w.null();
    return;
  }
  if (e.attempted_ms > captured_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("command");
  writeAttemptCommand(w, e);
  w.raw(",");
  w.key("status");
  w.token(transportName(e.transport.status));
  w.raw(",");
  w.key("error");
  w.token(transportErrorName(e.transport.error));
  w.raw("}");
}

inline void writeSuccess(StatusJsonWriter& w, const OutputHistoryEntry& e,
                         std::uint64_t captured_ms) noexcept {
  if (!e.has_success) {
    w.null();
    return;
  }
  if (!e.restored && e.successful_ms > captured_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("state");
  w.token(binaryName(e.successful_state));
  w.raw(",");
  w.key("source");
  e.restored ? w.null() : w.token(sourceName(e.successful_source));
  w.raw(",");
  w.key("at_ms");
  e.restored ? w.null() : w.integer(e.successful_ms);
  w.raw(",");
  w.key("provenance");
  w.token(e.restored ? "restored" : "current_boot");
  w.raw("}");
}

inline void writePhysical(StatusJsonWriter& w, const OutputHistoryEntry& e,
                          std::uint64_t captured_ms) noexcept {
  if (e.physical.state == output::PhysicalOutputState::Unknown) {
    w.null();
    return;
  }
  if (e.physical.observed_ms > captured_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("state");
  w.token(physicalName(e.physical.state));
  w.raw(",");
  w.key("observed_ms");
  w.integer(e.physical.observed_ms);
  w.raw(",");
  w.key("independent");
  w.boolean(e.physical.has_independent_feedback);
  w.raw("}");
}

inline const char* configuredRfRoleName(output::OutputEndpointRole role) noexcept {
  switch (role) {
  case output::OutputEndpointRole::ExhaustFan:
    return "exhaust_fan";
  case output::OutputEndpointRole::ScheduledLight:
    return "light";
  case output::OutputEndpointRole::Humidifier:
    return "humidifier";
  case output::OutputEndpointRole::Heater:
    return "heater";
  case output::OutputEndpointRole::Cooler:
    return "cooler";
  case output::OutputEndpointRole::Dehumidifier:
    return "dehumidifier";
  case output::OutputEndpointRole::Co2Doser:
    return "co2_doser";
  }
  return nullptr;
}

inline void writeEndpoint(StatusJsonWriter& w, const OutputHistoryEntry& e,
                          std::uint64_t captured_ms) noexcept {
  if (!output::isValidOutputEndpoint(e.endpoint)) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("endpoint_id");
  w.integer(e.endpoint);
  w.raw(",");
  w.key("requested");
  writeRequested(w, e);
  w.raw(",");
  w.key("resolved");
  e.has_resolved ? w.token(binaryName(e.resolved_state)) : w.null();
  w.raw(",");
  w.key("attempt");
  writeAttempt(w, e, captured_ms);
  w.raw(",");
  w.key("last_successful_command");
  writeSuccess(w, e, captured_ms);
  w.raw(",");
  w.key("physical_observation");
  writePhysical(w, e, captured_ms);
  if (e.rf_slot != 0U) {
    if (e.rf_slot > 3U || e.rf_min_on_ms > 3600000U || e.rf_min_off_ms > 3600000U ||
        !configuredRfRoleName(e.rf_role)) {
      w.reject();
      return;
    }
    w.raw(",");
    w.key("rf_binding");
    w.raw("{");
    w.key("slot");
    w.integer(e.rf_slot);
    w.raw(",");
    w.key("role");
    w.token(configuredRfRoleName(e.rf_role));
    w.raw(",");
    w.key("min_on_ms");
    w.integer(e.rf_min_on_ms);
    w.raw(",");
    w.key("min_off_ms");
    w.integer(e.rf_min_off_ms);
    w.raw("}");
  }
  using Mode = OutputHistoryEntry::ControlMode;
  if (e.control_mode != Mode::Unavailable) {
    const char* mode = e.control_mode == Mode::Locked   ? "locked"
                       : e.control_mode == Mode::Auto   ? "auto"
                       : e.control_mode == Mode::Manual ? "manual"
                                                        : nullptr;
    w.raw(",");
    w.key("owner_mode");
    w.raw("{");
    w.key("mode");
    w.token(mode);
    w.raw(",");
    w.key("manual_requested");
    e.control_mode == Mode::Manual ? w.token(binaryName(e.manual_requested)) : w.null();
    w.raw("}");
  }
  w.raw("}");
}

inline void writeOutputs(StatusJsonWriter& w, const OutputHistory& history,
                         std::uint64_t snapshot_ms) noexcept {
  if (!history.available) {
    w.null();
    return;
  }
  if (history.count > history.entries.size() || history.captured_ms > snapshot_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("captured_ms");
  w.integer(history.captured_ms);
  w.raw(",");
  w.key("endpoints");
  w.raw("[");
  for (std::size_t i = 0; i < history.count; ++i) {
    for (std::size_t j = 0; j < i; ++j) {
      if (history.entries[j].endpoint == history.entries[i].endpoint) {
        w.reject();
        return;
      }
    }
    if (i != 0U)
      w.raw(",");
    writeEndpoint(w, history.entries[i], history.captured_ms);
  }
  w.raw("]}");
}

inline void writeWifi(StatusJsonWriter& w, const WifiEvidence& wifi,
                      std::uint64_t snapshot_ms) noexcept {
  if (wifi.captured_ms > snapshot_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("state");
  w.token(wifiName(wifi.state));
  w.raw(",");
  w.key("captured_ms");
  w.integer(wifi.captured_ms);
  w.raw("}");
}

inline void writeStorage(StatusJsonWriter& w, const StorageEvidence& s,
                         std::uint64_t snapshot_ms) noexcept {
  if (!s.available) {
    w.null();
    return;
  }
  if (s.captured_ms > snapshot_ms || (s.has_write && s.last_write_ms > s.captured_ms)) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("captured_ms");
  w.integer(s.captured_ms);
  w.raw(",");
  w.key("backend");
  w.token(storageName(s.backend));
  w.raw(",");
  w.key("sd_mounted");
  w.boolean(s.sd_mounted);
  w.raw(",");
  w.key("last_write_ms");
  s.has_write ? w.integer(s.last_write_ms) : w.null();
  w.raw(",");
  w.key("write_errors");
  w.integer(s.write_errors);
  w.raw(",");
  w.key("queue_drops");
  w.integer(s.queue_drops);
  w.raw("}");
}

inline void writeProfile(StatusJsonWriter& w, const ProfileEvidence& p,
                         std::uint64_t snapshot_ms) noexcept {
  if (!p.available) {
    w.null();
    return;
  }
  if (p.captured_ms > snapshot_ms) {
    w.reject();
    return;
  }
  w.raw("{");
  w.key("captured_ms");
  w.integer(p.captured_ms);
  w.raw(",");
  w.key("active_origin");
  w.token(profileName(p.active_origin));
  w.raw(",");
  w.key("active_generation");
  p.active_generation_known ? w.integer(p.active_generation) : w.null();
  w.raw(",");
  w.key("stored_generation");
  p.stored_generation_known ? w.integer(p.stored_generation) : w.null();
  w.raw(",");
  w.key("activation_admitted");
  w.boolean(p.activation_admitted);
  w.raw("}");
}

inline void writeHealth(StatusJsonWriter& w, const HealthEvidence& h,
                        std::uint64_t snapshot_ms) noexcept {
  w.raw("{");
  w.key("wifi");
  writeWifi(w, h.wifi, snapshot_ms);
  w.raw(",");
  w.key("storage");
  writeStorage(w, h.storage, snapshot_ms);
  w.raw(",");
  w.key("profile");
  writeProfile(w, h.profile, snapshot_ms);
  w.raw("}");
}

// Encode only a snapshot that the caller has checked for freshness.
// Return zero and clear the caller's buffer on invalid or oversized evidence.
inline std::size_t encodeNativeStatus(const CycleSnapshot& s, char* buffer,
                                      std::size_t capacity) noexcept {
  StatusJsonWriter w(buffer, capacity);
  if (s.generation == 0U) {
    w.reject();
    return 0U;
  }
  w.raw("{");
  w.key("kind");
  w.token("bloomml.native-status");
  w.raw(",");
  w.key("schema_version");
  w.integer(1U);
  w.raw(",");
  w.key("boot_id");
  w.bootId(s.boot_id);
  w.raw(",");
  w.key("generation");
  w.integer(s.generation);
  w.raw(",");
  w.key("captured_ms");
  w.integer(s.captured_ms);
  w.raw(",");
  w.key("cycle");
  writeCycle(w, s.evidence);
  w.raw(",");
  w.key("supervisor");
  writeSupervisor(w, s.evidence.supervisor);
  w.raw(",");
  w.key("outputs");
  writeOutputs(w, s.evidence.outputs, s.captured_ms);
  w.raw(",");
  w.key("health");
  writeHealth(w, s.evidence.health, s.captured_ms);
  if (s.evidence.local_clock_visible) {
    const auto& rtc = s.evidence.rtc;
    const auto last_sync = s.evidence.last_ntp_sync_unix_s;
    // DS3231 supports 2000–2199; network recovery accepts only 2020–2099.
    if ((rtc.valid && (rtc.unix_time_s < 946684800ULL || rtc.unix_time_s > 7258118399ULL)) ||
        (!rtc.valid && rtc.unix_time_s != 0U) ||
        (last_sync != 0U && (last_sync < 1577836800ULL || last_sync > 4102444799ULL))) {
      w.reject();
      return 0U;
    }
    w.raw(",");
    w.key("local_clock");
    w.raw("{");
    w.key("valid");
    w.boolean(rtc.valid);
    w.raw(",");
    w.key("unix_time_s");
    rtc.valid ? w.integer(rtc.unix_time_s) : w.null();
    w.raw(",");
    w.key("last_ntp_sync_unix_s");
    last_sync != 0U ? w.integer(last_sync) : w.null();
    w.raw("}");
  }
  w.raw("}");
  return w.size();
}

} // namespace growbox::app::climate_io::runtime::admin
