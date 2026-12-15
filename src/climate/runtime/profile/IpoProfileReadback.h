#pragma once

#include "climate/runtime/profile/IpoProfileNvsJournal.h"
#include "climate/runtime/schedule/RuntimeScheduleProfile.h"

#include "climate/output/control/OutputManualControl.h"
#include <cstdint>

namespace growbox::app::climate_io::runtime::profile {

// One observer-only projection, suitable for console/telemetry and a future
// local device status API. Never equate stored bytes with active control state.
struct ProfileOwnerEndpoint {
  output::OwnerOutputMode mode{};
  output::OutputEndpointRole role{};
  std::uint32_t locator{}, min_on_ms{}, min_off_ms{};
  bool admitted{};
};
struct ProfileOwnerContext {
  std::uint64_t boot_id{}, configuration_generation{};
  std::array<ProfileOwnerEndpoint, output::kOutputEndpointCapacity> endpoints{};
  std::size_t count{};
};
struct IpoProfileReadback final {
  ProfileOwnerContext owner{};
  bool runtime_valid{false};
  bool runtime_quiesced{false};
  bool automation_requested{}, fault_locked{};
  bool active_is_builtin_mint{true};
  bool active_is_neutral_ram{false}; // actual inventory and schedule readback, not stored
  std::uint32_t active_neutral_fingerprint{0U};
  std::uint32_t active_ram_generation{0U};
  std::uint32_t active_schedule_hash{0U};
  IpoJournalStatus journal_status{IpoJournalStatus::StorageUnavailable};
  bool stored_record_valid{false};
  bool stored_is_backup{false};
  bool stored_is_neutral_draft{false};
  std::uint32_t stored_generation{0U};
  std::uint32_t stored_record_fingerprint{0U};
  bool stored_fingerprint_valid{false};
};

inline IpoProfileReadback buildIpoProfileReadback(const RuntimeScheduleProfileOwner& active,
                                                  const IpoJournalReadResult& store) noexcept {
  IpoProfileReadback result{};
  result.runtime_valid = active.valid();
  result.active_is_builtin_mint = active.bootDefaultMint();
  result.active_ram_generation = active.generation();
  if (result.runtime_valid) {
    result.active_schedule_hash = runtimeScheduleFingerprint(active.active());
  }
  result.journal_status = store.status;
  result.stored_record_valid =
      store.stored && (store.status == IpoJournalStatus::Ok ||
                       store.status == IpoJournalStatus::RecoveredFromBackup);
  result.stored_is_backup = result.stored_record_valid && store.selected_backup;
  if (result.stored_record_valid) {
    result.stored_is_neutral_draft = store.profile.kind == IpoStoredProfileKind::NeutralDraft;
    result.stored_generation = store.profile.generation;
    result.stored_fingerprint_valid = store.stored_fingerprint_valid;
    if (result.stored_fingerprint_valid) {
      result.stored_record_fingerprint = store.stored_record_fingerprint;
    }
  }
  // Critically: stored_record_valid is NEVER runtime-activation evidence.
  // Only the verified transaction owner can attest current active inventory.
  return result;
}

} // namespace growbox::app::climate_io::runtime::profile
