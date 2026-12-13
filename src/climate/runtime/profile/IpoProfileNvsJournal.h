#pragma once

#include "climate/runtime/profile/IpoProfileWire.h"

#include <cstdint>

namespace growbox::app::climate_io::runtime::profile {

// Separate namespace from OutputSupervisor output-state persistence.
// No global NVS init or erase here: RuntimeNvsOwner remains sole owner.
// Production boot reads this journal for diagnostics; physical apply remains gated.
enum class IpoJournalStatus : std::uint8_t {
  Ok,
  NotFound,
  RecoveredFromBackup,
  StorageUnavailable,
  Corrupt,
  InvalidCandidate,
  GenerationConflict,
  WriteFailed,
  ReadbackFailed
};

struct IpoJournalReadResult {
  IpoJournalStatus status{IpoJournalStatus::StorageUnavailable};
  DurableIpoProfile profile{};
  bool stored{false};
  bool selected_backup{false};
  std::uint32_t stored_record_fingerprint{0U}; // CRC32 of validated payload, excluding CRC trailer
  bool stored_fingerprint_valid{false};
};

class IpoProfileNvsJournal final {
public:
  IpoJournalReadResult load() noexcept;

  // Never a physical apply: stores an admitted, explicitly validated
  // candidate in the other slot, verifies it and only then flips selector.
  // Expected generation prevents stale overwrites. No output state mutation.
  IpoJournalStatus commit(const DurableIpoProfile& candidate,
                          std::uint32_t expected_generation) noexcept;

  // Stored-only typed draft, using the SAME journal, generation and slots.
  // No production transport calls this method; native writes and downgrade
  // compatibility require H3 qualification before use on hardware.
  IpoJournalStatus commitNeutralDraft(const NeutralClimateProfile& draft,
                                      std::uint32_t expected_generation) noexcept;

  // Roll back only the last committed successor under the single-owner gate.
  // Generation 0 means the namespace was empty before the transaction.
  // This does NOT apply or actuate an output.
  IpoJournalStatus rollbackTo(std::uint32_t expected_current_generation,
                              std::uint32_t previous_generation) noexcept;

private:
  // Separate exact write/read buffers on the serialized journal owner.
  EncodedIpoProfile read_buffer_{}, write_buffer_{};
  IpoJournalStatus commitRecord(const DurableIpoProfile& candidate,
                                std::uint32_t expected_generation) noexcept;
};

} // namespace growbox::app::climate_io::runtime::profile
