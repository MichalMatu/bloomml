#pragma once

#include "climate/runtime/profile/IpoProfileJsonDecode.h"
#include "climate/runtime/profile/IpoProfileNvsJournal.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace growbox::app::climate_io::runtime::profile {

// No transport and no active apply: this coordinator handles only a validated
// staging transaction. A future authenticated transport may call it from ONE
// serialized owner task, after focused firmware and power-loss qualification.
// Persistence success never implies physical execution or active runtime state.
enum class IpoStagingStatus : std::uint8_t {
  Prepared,
  StoredNotApplied,
  InvalidJson,
  UnsupportedHardware,
  ProfileCorrupt,
  StorageUnavailable,
  GenerationConflict,
  NotPrepared,
  WriteFailed,
  ReadbackFailed,
  InvalidNeutralProfile
};
struct IpoStagePreview {
  IpoStagingStatus status{IpoStagingStatus::InvalidJson};
  std::uint32_t base_generation{0U};
  std::uint32_t candidate_generation{0U};
  std::uint32_t candidate_crc32{0U};
  bool valid_candidate{false};
  bool active_runtime_changed{false};
  bool fixed_runtime_bindings_match{false};
  // Separate software compilation from durable/physical admission.
  IpoJsonStatus json_status{IpoJsonStatus::InvalidJson};
  NeutralProfileStatus neutral_status{NeutralProfileStatus::InvalidInventory};
  bool neutral_compiled{false};
  ::growbox::ipo::CrowPanelAdmissionStatus board_status{
      ::growbox::ipo::CrowPanelAdmissionStatus::InvalidGraph};
};

class IpoProfileStagingCoordinator final {
public:
  explicit IpoProfileStagingCoordinator(IpoProfileNvsJournal& journal) noexcept
      : journal_(journal) {}

  IpoStagePreview prepare(const char* json, std::size_t length,
                          NeutralCompilation* neutral = nullptr) noexcept {
    cancel();
    if (neutral)
      *neutral = {};
    IpoStagePreview preview{};
    const auto current = journal_.load();
    if (current.status == IpoJournalStatus::StorageUnavailable) {
      preview.status = IpoStagingStatus::StorageUnavailable;
      return preview;
    }
    if (current.status == IpoJournalStatus::Corrupt ||
        current.status == IpoJournalStatus::RecoveredFromBackup) {
      preview.status = IpoStagingStatus::ProfileCorrupt;
      return preview;
    }
    if (current.status != IpoJournalStatus::Ok && current.status != IpoJournalStatus::NotFound) {
      preview.status = IpoStagingStatus::StorageUnavailable;
      return preview;
    }
    const std::uint32_t generation =
        current.status == IpoJournalStatus::Ok ? current.profile.generation : 0U;
    if (generation == std::numeric_limits<std::uint32_t>::max()) {
      preview.status = IpoStagingStatus::GenerationConflict;
      return preview;
    }
    auto& compilation = neutral ? *neutral : compilation_scratch_;
    decodeIpoDeviceProfileJsonInto(json, length, generation + 1U, decoded_scratch_, &compilation);
    const auto& decoded = decoded_scratch_;
    preview.json_status = decoded.status;
    preview.board_status = decoded.board_status;
    preview.neutral_status = compilation.status;
    preview.neutral_compiled = compilation.valid();
    if (!decoded.admitted) {
      preview.status = decoded.status == IpoJsonStatus::UnsupportedBoard
                           ? IpoStagingStatus::UnsupportedHardware
                           : IpoStagingStatus::InvalidJson;
      return preview;
    }
    if (!compilation.valid()) {
      preview.status = IpoStagingStatus::InvalidNeutralProfile;
      return preview;
    }
    if (encodeIpoProfile(decoded.profile, prepared_encoding_) != IpoProfileCodecStatus::Ok ||
        prepared_encoding_.size == 0U) {
      preview.status = IpoStagingStatus::UnsupportedHardware;
      return preview;
    }
    prepared_ = decoded.profile;
    base_generation_ = generation;
    prepared_crc32_ = profileRecordFingerprint(prepared_encoding_);
    ready_ = true;

    preview.status = IpoStagingStatus::Prepared;
    preview.base_generation = generation;
    preview.candidate_generation = prepared_.generation;
    preview.candidate_crc32 = prepared_crc32_;
    preview.valid_candidate = true;
    return preview;
  }

  IpoStagePreview prepareNeutralRam(const char* json, std::size_t length,
                                    std::uint32_t active_generation,
                                    NeutralCompilation* neutral = nullptr) noexcept {
    cancel();
    IpoStagePreview preview{};
    if (neutral)
      *neutral = {};
    if (active_generation == std::numeric_limits<std::uint32_t>::max()) {
      preview.status = IpoStagingStatus::GenerationConflict;
      return preview;
    }
    auto& compilation = neutral ? *neutral : compilation_scratch_;
    decodeIpoDeviceProfileJsonInto(json, length, active_generation + 1U, decoded_scratch_,
                                   &compilation);
    const auto& decoded = decoded_scratch_;
    preview.json_status = decoded.status;
    preview.board_status = decoded.board_status;
    preview.neutral_status = compilation.status;
    preview.neutral_compiled = compilation.valid();
    if (!compilation.valid()) {
      preview.status = IpoStagingStatus::InvalidNeutralProfile;
      return preview;
    }
    if (!makeNeutralDraftRecord(compilation.profile, active_generation + 1U, prepared_) ||
        encodeIpoProfile(prepared_, prepared_encoding_) != IpoProfileCodecStatus::Ok) {
      preview.status = IpoStagingStatus::InvalidNeutralProfile;
      return preview;
    }
    base_generation_ = active_generation;
    prepared_crc32_ = profileRecordFingerprint(prepared_encoding_);
    ready_ = true;
    ram_only_ = true;
    preview.status = IpoStagingStatus::Prepared;
    preview.base_generation = base_generation_;
    preview.candidate_generation = prepared_.generation;
    preview.candidate_crc32 = prepared_crc32_;
    preview.valid_candidate = true;
    return preview;
  }

  IpoStagePreview prepareStoredNeutral(std::uint32_t active_generation) noexcept {
    cancel();
    IpoStagePreview preview{};
    const auto stored = journal_.load();
    if (stored.status != IpoJournalStatus::Ok || !stored.stored ||
        !stored.stored_fingerprint_valid ||
        stored.profile.kind != IpoStoredProfileKind::NeutralDraft) {
      preview.status = stored.status == IpoJournalStatus::StorageUnavailable
                           ? IpoStagingStatus::StorageUnavailable
                           : IpoStagingStatus::InvalidNeutralProfile;
      return preview;
    }
    if (active_generation == std::numeric_limits<std::uint32_t>::max()) {
      preview.status = IpoStagingStatus::GenerationConflict;
      return preview;
    }
    auto& draft = compilation_scratch_.profile;
    if (!restoreNeutralDraft(stored.profile, draft) ||
        !makeNeutralDraftRecord(draft, active_generation + 1U, prepared_) ||
        encodeIpoProfile(prepared_, prepared_encoding_) != IpoProfileCodecStatus::Ok) {
      preview.status = IpoStagingStatus::InvalidNeutralProfile;
      return preview;
    }
    base_generation_ = active_generation;
    prepared_crc32_ = profileRecordFingerprint(prepared_encoding_);
    ready_ = ram_only_ = true;
    preview.status = IpoStagingStatus::Prepared;
    preview.base_generation = base_generation_;
    preview.candidate_generation = prepared_.generation;
    preview.candidate_crc32 = prepared_crc32_;
    preview.valid_candidate = preview.neutral_compiled = true;
    preview.neutral_status = NeutralProfileStatus::Ok;
    return preview;
  }

  IpoStagingStatus commitStoredOnly(std::uint32_t expected_candidate_crc,
                                    std::uint32_t expected_base_generation) noexcept {
    if (!ready_ || ram_only_)
      return IpoStagingStatus::NotPrepared;
    if (expected_candidate_crc != prepared_crc32_ || expected_base_generation != base_generation_) {
      return IpoStagingStatus::GenerationConflict;
    }
    const IpoJournalStatus journal_status = journal_.commit(prepared_, base_generation_);
    if (journal_status != IpoJournalStatus::Ok) {
      cancel();
      if (journal_status == IpoJournalStatus::GenerationConflict)
        return IpoStagingStatus::GenerationConflict;
      if (journal_status == IpoJournalStatus::Corrupt ||
          journal_status == IpoJournalStatus::RecoveredFromBackup)
        return IpoStagingStatus::ProfileCorrupt;
      if (journal_status == IpoJournalStatus::StorageUnavailable)
        return IpoStagingStatus::StorageUnavailable;
      return IpoStagingStatus::WriteFailed;
    }
    const auto stored = journal_.load();
    if (stored.status != IpoJournalStatus::Ok ||
        stored.profile.generation != prepared_.generation) {
      cancel();
      return IpoStagingStatus::ReadbackFailed;
    }
    auto& check = readback_encoding_;
    if (encodeIpoProfile(stored.profile, check) != IpoProfileCodecStatus::Ok ||
        check.size != prepared_encoding_.size ||
        std::memcmp(check.bytes.data(), prepared_encoding_.bytes.data(), check.size) != 0) {
      cancel();
      return IpoStagingStatus::ReadbackFailed;
    }
    cancel();
    // Durable only. No change to RuntimeScheduleProfileOwner, no output intent.
    return IpoStagingStatus::StoredNotApplied;
  }

  void cancel() noexcept {
    prepared_ = {};
    prepared_encoding_ = {};
    prepared_crc32_ = 0U;
    base_generation_ = 0U;
    ready_ = false;
    ram_only_ = false;
  }

  bool hasPreparedCandidate() const noexcept {
    return ready_;
  }
  // Read-only within the exclusive transaction owner's preview lifetime.
  const DurableIpoProfile* preparedProfile() const noexcept {
    return ready_ ? &prepared_ : nullptr;
  }

private:
  IpoProfileNvsJournal& journal_;
  DurableIpoProfile prepared_{};
  EncodedIpoProfile prepared_encoding_{};
  // Scratch belongs to the single serialized owner, not to the control stack.
  NeutralCompilation compilation_scratch_{};
  IpoJsonDecodeResult decoded_scratch_{};
  EncodedIpoProfile readback_encoding_{};
  std::uint32_t prepared_crc32_{0U};
  std::uint32_t base_generation_{0U};
  bool ready_{false};
  bool ram_only_{false};
};

} // namespace growbox::app::climate_io::runtime::profile
