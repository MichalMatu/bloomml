#pragma once

#include "climate/runtime/admin/MeasurementView.h"
#include "climate/runtime/profile/IpoProfileReadback.h"
#include "climate/storage/Stage27StorageTypes.h"

namespace growbox::app::climate_io::runtime::admin {

enum class WifiEvidenceState : std::uint8_t { Unknown, Disconnected, IpReady };
enum class ProfileOrigin : std::uint8_t { Unknown, BuiltinMint, OperatorV2 };

struct WifiEvidence {
  WifiEvidenceState state = WifiEvidenceState::Unknown;
  std::uint64_t captured_ms = 0U;
};

struct StorageEvidence {
  bool available = false;
  std::uint64_t captured_ms = 0U;
  storage::Stage27StorageBackendKind backend = storage::Stage27StorageBackendKind::None;
  bool sd_mounted = false;
  bool has_write = false;
  std::uint64_t last_write_ms = 0U;
  std::uint32_t write_errors = 0U;
  std::uint32_t queue_drops = 0U;
};

struct ProfileEvidence {
  bool available = false;
  std::uint64_t captured_ms = 0U;
  ProfileOrigin active_origin = ProfileOrigin::Unknown;
  bool active_generation_known = false;
  std::uint32_t active_generation = 0U;
  bool stored_generation_known = false;
  std::uint32_t stored_generation = 0U;
  bool activation_admitted = false;
};

struct HealthEvidence {
  WifiEvidence wifi{};
  StorageEvidence storage{};
  ProfileEvidence profile{};
};

// Association/IP readiness is not proof of Internet or Shelly reachability.
// Unknown includes absent, initializing and failed provisioning owners.
inline WifiEvidence projectWifi(bool started, bool ip_ready, std::uint64_t now_ms) noexcept {
  if (now_ms > kMaxWireInteger)
    return {};
  return {ip_ready ? WifiEvidenceState::IpReady
                   : (started ? WifiEvidenceState::Disconnected : WifiEvidenceState::Unknown),
          now_ms};
}

// Storage status is existing atomic diagnostics, not a transactional disk
// snapshot. last_write_ms is the timestamp of the last persisted record.
inline StorageEvidence projectStorage(const storage::Stage27StorageStatus& status,
                                      std::uint64_t now_ms) noexcept {
  if (now_ms > kMaxWireInteger || status.last_write_ms > now_ms)
    return {};
  StorageEvidence out{};
  out.available = true;
  out.captured_ms = now_ms;
  out.backend = status.active_backend;
  out.sd_mounted = status.sd_mounted;
  out.has_write = status.last_write_ms != 0U;
  out.last_write_ms = status.last_write_ms;
  out.write_errors = status.write_errors;
  out.queue_drops = status.queue_drops;
  return out;
}

// The production gate is closed. Stored generations are never evidence of
// an active profile; use only the transaction owner's readback.
inline ProfileEvidence projectProfile(const profile::IpoProfileReadback& readback,
                                      std::uint64_t now_ms) noexcept {
  if (now_ms > kMaxWireInteger)
    return {};
  ProfileEvidence out{};
  out.available = true;
  out.captured_ms = now_ms;
  out.active_generation_known = readback.runtime_valid;
  if (readback.runtime_valid) {
    out.active_generation = readback.active_ram_generation;
    if (readback.active_is_builtin_mint != readback.active_is_operator_v2)
      out.active_origin = readback.active_is_builtin_mint ? ProfileOrigin::BuiltinMint
                                                        : ProfileOrigin::OperatorV2;
  }
  out.stored_generation_known = readback.stored_record_valid;
  if (out.stored_generation_known)
    out.stored_generation = readback.stored_generation;
  return out;
}

} // namespace growbox::app::climate_io::runtime::admin
