#pragma once

#include "climate/runtime/profile/IpoProfileReadback.h"
#include "climate/runtime/profile/IpoProfileStagingCoordinator.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace growbox::app::climate_io::runtime::profile {

// Caller must serialize operations outside the 1-second control hot path.
// Gate contract: independently qualify board SHA, sensor freshness, lamp
// interlocks and a quiesced OutputSupervisor; keep the interlock throughout
// commit/apply/readback; emergencyLock must be latched beyond end().
class IpoActivationSafetyGate {
public:
  virtual ~IpoActivationSafetyGate() = default;
  virtual bool begin(const DurableIpoProfile& candidate) noexcept = 0;
  virtual bool beginStoredBoot(const DurableIpoProfile& candidate) noexcept {
    return begin(candidate);
  }
  virtual bool stillSafe() noexcept = 0;
  virtual void emergencyLock() noexcept = 0;
  virtual void end() noexcept = 0;
  virtual bool configureShellyIdentity(std::string_view, bool) noexcept {
    return false;
  }
  virtual bool requestQuiesce(bool) noexcept {
    return false;
  }
  virtual bool recordRfOffObservation(std::uint32_t, std::uint64_t) noexcept {
    return false;
  }
  virtual ProfileOwnerContext ownerContext() const noexcept {
    return {};
  }
  virtual bool storedIdentityMatches(const DurableIpoProfile&) const noexcept {
    return false;
  }
  virtual bool sealStoredIdentity(const DurableIpoProfile&) noexcept {
    return false;
  }
  virtual bool quiesced() const noexcept {
    return false;
  }
  virtual bool neutralRamSupported() const noexcept {
    return false;
  }
  virtual bool applyNeutral(const DurableIpoProfile&) noexcept {
    return false;
  }
  virtual bool matchesNeutral(const DurableIpoProfile&) const noexcept {
    return false;
  }
  virtual bool restoreNeutral() noexcept {
    return false;
  }
};

// Production remains fail-closed until exact-SHA hardware qualification and
// a supervisor-owned safe transition are explicitly implemented.
class ClosedIpoActivationGate final : public IpoActivationSafetyGate {
public:
  bool begin(const DurableIpoProfile&) noexcept override {
    return false;
  }
  bool stillSafe() noexcept override {
    return false;
  }
  void emergencyLock() noexcept override {}
  void end() noexcept override {}
};

enum class IpoActivationResult : std::uint8_t {
  Idle,
  Prepared,
  NotPrepared,
  TokenConflict,
  GenerationConflict,
  InvalidCandidate,
  QualificationMissing,
  StorageFailed,
  SafetyChanged,
  RuntimeApplyFailed,
  ReadbackFailed,
  RolledBack,
  Quarantined,
  AppliedVerified,
  SavedVerified
};

class IpoProfileActivationTransaction final {
public:
  IpoProfileActivationTransaction(IpoProfileNvsJournal& journal,
                                  RuntimeScheduleProfileOwner& runtime,
                                  IpoJournalReadResult& observed_store,
                                  IpoActivationSafetyGate& gate,
                                  bool starts_with_mint = true) noexcept
      : journal_(journal), runtime_(runtime), observed_store_(observed_store), gate_(gate),
        staging_(journal), origin_mint_(starts_with_mint) {}

  // The preview token is the exact wire CRC32 + stored base generation.
  // Preview never changes NVS, active RAM, RF or other physical outputs.
  IpoStagePreview preview(const char* json, std::size_t length,
                          NeutralCompilation* neutral = nullptr) noexcept {
    stored_preview_ = false;
    preview_ = gate_.neutralRamSupported()
                   ? staging_.prepareNeutralRam(json, length, runtime_.generation(), neutral)
                   : staging_.prepare(json, length, neutral);
    const auto* prepared = staging_.preparedProfile();
    preview_.fixed_runtime_bindings_match =
        prepared && ::growbox::ipo::matchesCrowPanelFixedRuntimeBindings(prepared->graph);
    expected_runtime_generation_ = runtime_.generation();
    expected_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
    last_ = preview_.valid_candidate ? IpoActivationResult::Prepared
                                     : IpoActivationResult::InvalidCandidate;
    return preview_;
  }

  // One boot-owned preview; authenticated operator operations supersede it.
  // Stored bytes never substitute for the live activation gate.
  bool armStoredBootRestore(std::uint64_t now) noexcept {
    if (boot_restore_armed_ || boot_restore_finished_ || runtime_.generation() != 0U ||
        !gate_.neutralRamSupported() || observed_store_.status != IpoJournalStatus::Ok ||
        !observed_store_.stored || !observed_store_.stored_fingerprint_valid ||
        observed_store_.profile.kind != IpoStoredProfileKind::NeutralDraft)
      return false;
    const auto token = previewStoredNeutral();
    if (!token.valid_candidate) {
      boot_restore_finished_ = true;
      return false;
    }
    boot_restore_armed_ = true;
    boot_restore_started_ = now;
    boot_restore_next_ = now;
    return true;
  }
  void cancelStoredBootRestore() noexcept {
    if (boot_restore_armed_)
      cancelPrepared();
    boot_restore_armed_ = false;
    boot_restore_finished_ = true;
  }
  bool serviceStoredBootRestore(std::uint64_t now) noexcept {
    if (!boot_restore_armed_)
      return false;
    if (now < boot_restore_started_ || now - boot_restore_started_ >= 120000U) {
      cancelStoredBootRestore();
      return false;
    }
    if (now < boot_restore_next_)
      return false;
    boot_restore_next_ = now + 2000U;
    const auto result = activate(preview_.base_generation, preview_.candidate_crc32);
    if (result == IpoActivationResult::QualificationMissing)
      return false;
    cancelStoredBootRestore();
    return result == IpoActivationResult::AppliedVerified;
  }
  IpoStagePreview previewStoredNeutral() noexcept {
    if (!gate_.neutralRamSupported()) {
      cancelPrepared();
      last_ = IpoActivationResult::QualificationMissing;
      return {};
    }
    cancelPrepared();
    observed_store_ = journal_.load();
    if (observed_store_.status != IpoJournalStatus::Ok || !observed_store_.stored ||
        !gate_.storedIdentityMatches(observed_store_.profile)) {
      last_ = IpoActivationResult::QualificationMissing;
      return {};
    }
    preview_ = staging_.prepareStoredNeutral(runtime_.generation());
    stored_preview_ = preview_.valid_candidate;
    expected_runtime_generation_ = runtime_.generation();
    expected_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
    last_ = preview_.valid_candidate ? IpoActivationResult::Prepared
                                     : IpoActivationResult::InvalidCandidate;
    return preview_;
  }

  // Explicit authenticated durable save of the currently verified graph,
  // while quiesced. This never changes the active graph, output-state NVS,
  // relay truth or identity admission. Stored drafts need requalification.
  IpoActivationResult saveActiveNeutral(bool (*admitted)(const void*) noexcept = nullptr,
                                        const void* admission_context = nullptr) noexcept {
    const auto authorized = [&]() noexcept { return !admitted || admitted(admission_context); };
    if (!authorized() || !gate_.quiesced() || !readback().active_is_neutral_ram)
      return finish(IpoActivationResult::QualificationMissing);
    cancelPrepared();
    auto& before = storage_before_;
    before = journal_.load();
    observed_store_ = before;
    if (before.status != IpoJournalStatus::Ok && before.status != IpoJournalStatus::NotFound)
      return finish(IpoActivationResult::StorageFailed);
    const auto old_generation =
        before.status == IpoJournalStatus::Ok ? before.profile.generation : 0U;
    if (old_generation == std::numeric_limits<std::uint32_t>::max())
      return finish(IpoActivationResult::GenerationConflict);
    auto& draft = storage_draft_;
    if (!restoreNeutralDraft(verified_neutral_, draft))
      return finish(IpoActivationResult::InvalidCandidate);
    draft.source_generation = old_generation;
    auto& candidate = storage_candidate_;
    auto& expected = storage_expected_;
    if (!makeNeutralDraftRecord(draft, old_generation + 1U, candidate) ||
        encodeIpoProfile(candidate, expected) != IpoProfileCodecStatus::Ok)
      return finish(IpoActivationResult::InvalidCandidate);
    // Compare complete canonical bytes after normalizing generation. Avoid
    // extra flash wear only when both configuration and physical identity
    // are unchanged. A replacement needs a new generation, not a reseal of
    // the selected old generation.
    if (before.status == IpoJournalStatus::Ok &&
        before.profile.kind == IpoStoredProfileKind::NeutralDraft) {
      auto& check = storage_check_;
      before.profile.generation = candidate.generation;
      const bool same = encodeIpoProfile(before.profile, check) == IpoProfileCodecStatus::Ok &&
                        check.size == expected.size &&
                        std::memcmp(check.bytes.data(), expected.bytes.data(), check.size) == 0;
      before.profile.generation = old_generation;
      if (same && gate_.storedIdentityMatches(before.profile)) {
        if (!authorized() || !gate_.quiesced())
          return finish(IpoActivationResult::SafetyChanged);
        last_failure_ = IpoActivationResult::Idle;
        return finish(IpoActivationResult::SavedVerified);
      }
    }
    if (!authorized() || !gate_.quiesced())
      return finish(IpoActivationResult::SafetyChanged);
    // Seal the successor before flipping the journal selector. A power cut
    // leaves either the old matching pair or a new matching pair; no stale
    // seal may authorize a different generation/profile/device.
    if (!gate_.sealStoredIdentity(candidate))
      return finish(IpoActivationResult::StorageFailed);
    if (!authorized() || !gate_.quiesced())
      return finish(IpoActivationResult::SafetyChanged);
    const auto status = journal_.commitNeutralDraft(draft, old_generation);
    observed_store_ = journal_.load();
    auto& actual = storage_check_;
    const bool matches =
        observed_store_.status == IpoJournalStatus::Ok && observed_store_.stored &&
        observed_store_.stored_fingerprint_valid &&
        observed_store_.profile.generation == candidate.generation &&
        observed_store_.stored_record_fingerprint == profileRecordFingerprint(expected) &&
        encodeIpoProfile(observed_store_.profile, actual) == IpoProfileCodecStatus::Ok &&
        actual.size == expected.size &&
        std::memcmp(actual.bytes.data(), expected.bytes.data(), actual.size) == 0;
    if (status == IpoJournalStatus::Ok && matches && authorized() && gate_.quiesced() &&
        gate_.storedIdentityMatches(observed_store_.profile)) {
      last_failure_ = IpoActivationResult::Idle;
      return finish(IpoActivationResult::SavedVerified);
    }
    last_failure_ = matches && status == IpoJournalStatus::Ok ? IpoActivationResult::SafetyChanged
                                                              : IpoActivationResult::StorageFailed;
    bool restored = sameStore(before, observed_store_);
    if (!restored && observed_store_.status == IpoJournalStatus::Ok &&
        observed_store_.profile.generation == candidate.generation) {
      const auto rollback = journal_.rollbackTo(candidate.generation, old_generation);
      observed_store_ = journal_.load();
      restored = rollback == IpoJournalStatus::Ok && sameStore(before, observed_store_);
    }
    // A storage fault is not an actuator fault, but must be visible and
    // cannot authorize restoring uncertain bytes. Keep current RAM separate.
    return finish(restored ? IpoActivationResult::RolledBack : IpoActivationResult::StorageFailed);
  }

  bool configureShellyIdentity(std::string_view body, bool enroll) noexcept {
    return gate_.configureShellyIdentity(body, enroll);
  }

  bool requestQuiesce(bool pause) noexcept {
    return gate_.requestQuiesce(pause);
  }

  void cancelPreview() noexcept {
    cancelPrepared();
    last_ = IpoActivationResult::Idle;
  }

  // Forget a consumed or revoked preview without losing transaction evidence.
  // Never changes the active profile, journal or independent safety state.
  void forgetPreview() noexcept {
    cancelPrepared();
  }

  IpoActivationResult activate(std::uint32_t base_generation, std::uint32_t candidate_crc32,
                               bool (*admitted)(const void*) noexcept = nullptr,
                               const void* admission_context = nullptr) noexcept {
    const auto authorized = [&]() noexcept { return !admitted || admitted(admission_context); };
    if (!authorized())
      return finish(IpoActivationResult::QualificationMissing);
    if (!preview_.valid_candidate || !staging_.hasPreparedCandidate() ||
        staging_.preparedProfile() == nullptr)
      return finish(IpoActivationResult::NotPrepared);
    if (preview_.base_generation != base_generation || preview_.candidate_crc32 != candidate_crc32)
      return finish(IpoActivationResult::TokenConflict);
    if (runtime_.generation() != expected_runtime_generation_ ||
        runtimeScheduleFingerprint(runtime_.active()) != expected_runtime_hash_) {
      cancelPrepared();
      return finish(IpoActivationResult::GenerationConflict);
    }

    storage_candidate_ = *staging_.preparedProfile();
    const auto& candidate = storage_candidate_;
    if (stored_preview_) {
      auto& stored = storage_before_;
      stored = journal_.load();
      if (stored.status != IpoJournalStatus::Ok || !stored.stored ||
          !gate_.storedIdentityMatches(stored.profile))
        return finish(IpoActivationResult::QualificationMissing);
      stored.profile.generation = candidate.generation;
      auto& a = storage_expected_;
      auto& b = storage_check_;
      if (encodeIpoProfile(stored.profile, a) != IpoProfileCodecStatus::Ok ||
          encodeIpoProfile(candidate, b) != IpoProfileCodecStatus::Ok || a.size != b.size ||
          std::memcmp(a.bytes.data(), b.bytes.data(), a.size) != 0) {
        cancelPrepared();
        return finish(IpoActivationResult::GenerationConflict);
      }
    }
    if (candidate.kind == IpoStoredProfileKind::NeutralDraft)
      return activateNeutral(candidate, authorized);
    if (candidate.generation != preview_.candidate_generation ||
        validateDurableIpoProfile(candidate) != IpoProfileCodecStatus::Ok) {
      cancelPrepared();
      return finish(IpoActivationResult::InvalidCandidate);
    }
    if (!preview_.fixed_runtime_bindings_match)
      return finish(IpoActivationResult::QualificationMissing);
    if (!gate_.begin(candidate))
      return finish(IpoActivationResult::QualificationMissing);

    auto& before = storage_before_;
    before = journal_.load();
    const std::uint32_t old_stored_generation =
        before.status == IpoJournalStatus::Ok ? before.profile.generation : 0U;
    if ((before.status != IpoJournalStatus::Ok && before.status != IpoJournalStatus::NotFound) ||
        old_stored_generation != base_generation ||
        runtime_.generation() != expected_runtime_generation_ ||
        runtimeScheduleFingerprint(runtime_.active()) != expected_runtime_hash_) {
      gate_.end();
      cancelPrepared();
      return finish(IpoActivationResult::GenerationConflict);
    }
    if (!gate_.stillSafe() || !authorized()) {
      gate_.end();
      cancelPrepared();
      return finish(IpoActivationResult::SafetyChanged);
    }

    const RuntimeScheduleProfile previous_runtime = runtime_.active();
    const bool prior_mint = origin_mint_;
    const bool prior_v2 = origin_v2_;
    const std::uint32_t prior_crc = verified_store_crc_;
    const std::uint32_t prior_generation = verified_store_generation_;

    // Roll back both boundaries and verify their actual readback, including
    // the initial empty-NVS case. Never report success if either is uncertain.
    const auto rollback = [&](IpoActivationResult reason, bool ram_changed) noexcept {
      last_failure_ = reason;
      bool ram_ok = true;
      if (ram_changed)
        ram_ok = runtime_.replaceValidated(previous_runtime, runtime_.generation());
      observed_store_ = journal_.load();
      const auto& after_failure = observed_store_;
      bool nvs_ok = false;
      if (after_failure.status == IpoJournalStatus::Ok &&
          after_failure.profile.generation == candidate.generation)
        nvs_ok = journal_.rollbackTo(candidate.generation, old_stored_generation) ==
                 IpoJournalStatus::Ok;
      else
        nvs_ok = sameStore(before, after_failure);
      observed_store_ = journal_.load();
      nvs_ok = nvs_ok && sameStore(before, observed_store_);
      ram_ok = ram_ok && runtime_.valid() &&
               runtimeScheduleFingerprint(runtime_.active()) ==
                   runtimeScheduleFingerprint(previous_runtime);
      if (!ram_ok || !nvs_ok) {
        origin_mint_ = false;
        origin_v2_ = false;
        gate_.emergencyLock();
        gate_.end();
        cancelPrepared();
        return finish(IpoActivationResult::Quarantined);
      }
      origin_mint_ = prior_mint;
      origin_v2_ = prior_v2;
      verified_store_crc_ = prior_crc;
      verified_store_generation_ = prior_generation;
      verified_runtime_generation_ = runtime_.generation();
      verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
      gate_.end();
      cancelPrepared();
      return finish(IpoActivationResult::RolledBack);
    };

    const IpoStagingStatus saved = staging_.commitStoredOnly(candidate_crc32, base_generation);
    observed_store_ = journal_.load();
    if (saved != IpoStagingStatus::StoredNotApplied)
      return rollback(IpoActivationResult::StorageFailed, false);
    if (!gate_.stillSafe() || !authorized())
      return rollback(IpoActivationResult::SafetyChanged, false);

    // Only the shared schedule/Rule RAM owner is modified here. No direct
    // OutputSupervisor, RF433, GPIO, lamp-safety or ML command is created.
    if (!runtime_.replaceValidated(candidate.schedule, expected_runtime_generation_))
      return rollback(IpoActivationResult::RuntimeApplyFailed, false);
    if (!gate_.stillSafe() || !authorized())
      return rollback(IpoActivationResult::SafetyChanged, true);

    observed_store_ = journal_.load();
    const bool stored_matches =
        observed_store_.status == IpoJournalStatus::Ok && observed_store_.stored &&
        observed_store_.profile.kind == IpoStoredProfileKind::LegacyExecution &&
        observed_store_.stored_fingerprint_valid &&
        observed_store_.profile.generation == candidate.generation &&
        observed_store_.stored_record_fingerprint == candidate_crc32;
    const bool ram_matches = runtime_.valid() &&
                             runtime_.generation() == expected_runtime_generation_ + 1U &&
                             runtimeScheduleFingerprint(runtime_.active()) ==
                                 runtimeScheduleFingerprint(candidate.schedule);
    if (!stored_matches || !ram_matches)
      return rollback(IpoActivationResult::ReadbackFailed, true);
    // Final readback can take time; do not report success after safety is lost.
    if (!gate_.stillSafe() || !authorized())
      return rollback(IpoActivationResult::SafetyChanged, true);

    origin_mint_ = false;
    origin_v2_ = true;
    verified_store_crc_ = candidate_crc32;
    verified_store_generation_ = candidate.generation;
    verified_runtime_generation_ = runtime_.generation();
    verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
    gate_.end();
    cancelPrepared();
    last_failure_ = IpoActivationResult::Idle;
    return finish(IpoActivationResult::AppliedVerified);
  }

  // Observer truth is derived from actual RAM and NVS evidence. A stored
  // record alone cannot make active_is_operator_v2 true, even after reboot.
  IpoProfileReadback readback() const noexcept {
    IpoProfileReadback out = buildIpoProfileReadback(runtime_, observed_store_);
    out.runtime_quiesced = gate_.quiesced();
    const bool verified = origin_v2_ && out.runtime_valid && out.stored_record_valid &&
                          !out.stored_is_backup && !out.stored_is_neutral_draft &&
                          out.stored_fingerprint_valid &&
                          out.active_ram_generation == verified_runtime_generation_ &&
                          out.active_schedule_hash == verified_runtime_hash_ &&
                          out.stored_generation == verified_store_generation_ &&
                          out.stored_record_fingerprint == verified_store_crc_;
    out.active_is_operator_v2 = verified;
    out.active_is_neutral_ram = origin_neutral_ && out.runtime_valid &&
                                out.active_ram_generation == verified_runtime_generation_ &&
                                out.active_schedule_hash == verified_runtime_hash_ &&
                                gate_.matchesNeutral(verified_neutral_);
    if (out.active_is_neutral_ram) {
      out.active_neutral_fingerprint = verified_neutral_crc_;
      out.owner = gate_.ownerContext();
      if (out.owner.configuration_generation != out.active_ram_generation)
        out.owner = {};
    }
    out.active_is_builtin_mint =
        !verified && !out.active_is_neutral_ram && origin_mint_ &&
        out.active_schedule_hash == runtimeScheduleFingerprint(makeMintRuntimeScheduleProfile());
    return out;
  }

  IpoActivationResult lastResult() const noexcept {
    return last_;
  }
  IpoActivationResult lastFailure() const noexcept {
    return last_failure_;
  }

  bool readStoredNeutral(EncodedIpoProfile& record) const noexcept {
    record.size = 0U;
    if (observed_store_.status == IpoJournalStatus::NotFound)
      return true;
    const auto& stored = observed_store_.profile;
    if (!observed_store_.stored || !observed_store_.stored_fingerprint_valid)
      return false;
    return stored.kind == IpoStoredProfileKind::NeutralDraft &&
           encodeIpoProfile(stored, record) == IpoProfileCodecStatus::Ok;
  }

  // Native product admits only an empty journal or its current durable format.
  // Recovery of a damaged journal is not a migration or a normal save.
  bool currentConfigurationWritable() const noexcept {
    return observed_store_.status == IpoJournalStatus::NotFound ||
           (observed_store_.status == IpoJournalStatus::Ok && observed_store_.stored &&
            observed_store_.stored_fingerprint_valid &&
            observed_store_.profile.kind == IpoStoredProfileKind::NeutralDraft);
  }

  bool recordRfOffObservation(std::uint32_t slot, std::uint64_t now) noexcept {
    return gate_.recordRfOffObservation(slot, now);
  }

private:
  template <typename Authorized>
  IpoActivationResult activateNeutral(const DurableIpoProfile& candidate,
                                      const Authorized& authorized) noexcept {
    if (!gate_.neutralRamSupported() || candidate.generation != preview_.candidate_generation ||
        candidate.generation != expected_runtime_generation_ + 1U ||
        validateIpoStoredRecord(candidate) != IpoProfileCodecStatus::Ok) {
      cancelPrepared();
      return finish(IpoActivationResult::InvalidCandidate);
    }
    if (!authorized() ||
        !(boot_restore_armed_ ? gate_.beginStoredBoot(candidate) : gate_.begin(candidate)))
      return finish(IpoActivationResult::QualificationMissing);

    const auto previous_schedule = runtime_.active();
    const auto& previous_neutral = verified_neutral_;
    const bool prior_neutral = origin_neutral_;
    const bool prior_mint = origin_mint_;
    const bool prior_v2 = origin_v2_;
    const auto previous_crc = verified_neutral_crc_;
    const auto unchanged = [&]() noexcept {
      return runtime_.generation() == expected_runtime_generation_ &&
             runtimeScheduleFingerprint(runtime_.active()) == expected_runtime_hash_;
    };
    if (!unchanged() || !authorized() || !gate_.stillSafe()) {
      gate_.end();
      cancelPrepared();
      return finish(IpoActivationResult::SafetyChanged);
    }
    const auto rollback = [&](IpoActivationResult reason, bool schedule_changed) noexcept {
      last_failure_ = reason;
      // The gate owns the *actual* previous inventory, worker, output owner
      // and readback. A failed apply may have partially mutated the runtime.
      bool restored = gate_.restoreNeutral();
      if (schedule_changed)
        restored = runtime_.replaceValidated(previous_schedule, runtime_.generation()) && restored;
      restored = restored && runtime_.valid() &&
                 runtimeScheduleFingerprint(runtime_.active()) ==
                     runtimeScheduleFingerprint(previous_schedule);
      if (prior_neutral)
        restored = restored && gate_.matchesNeutral(previous_neutral);
      if (!restored) {
        origin_mint_ = origin_v2_ = origin_neutral_ = false;
        gate_.emergencyLock();
        gate_.end();
        cancelPrepared();
        return finish(IpoActivationResult::Quarantined);
      }
      origin_mint_ = prior_mint;
      origin_v2_ = prior_v2;
      origin_neutral_ = prior_neutral;
      verified_neutral_crc_ = previous_crc;
      verified_runtime_generation_ = runtime_.generation();
      verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
      gate_.end();
      cancelPrepared();
      return finish(IpoActivationResult::RolledBack);
    };

    // RAM-only activation: no legacy journal commit, no V3 physical NVS
    // change. Existing storage readback remains independent.
    if (!gate_.applyNeutral(candidate))
      return rollback(IpoActivationResult::RuntimeApplyFailed, false);
    if (!authorized() || !gate_.stillSafe() || !unchanged())
      return rollback(IpoActivationResult::SafetyChanged, false);
    if (!runtime_.replaceValidated(candidate.schedule, expected_runtime_generation_))
      return rollback(IpoActivationResult::RuntimeApplyFailed, false);
    if (!gate_.matchesNeutral(candidate) || runtime_.generation() != candidate.generation ||
        runtimeScheduleFingerprint(runtime_.active()) !=
            runtimeScheduleFingerprint(candidate.schedule))
      return rollback(IpoActivationResult::ReadbackFailed, true);
    if (!authorized() || !gate_.stillSafe())
      return rollback(IpoActivationResult::SafetyChanged, true);
    origin_mint_ = origin_v2_ = false;
    origin_neutral_ = true;
    verified_neutral_ = candidate;
    verified_neutral_crc_ = preview_.candidate_crc32;
    verified_runtime_generation_ = runtime_.generation();
    verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
    gate_.end();
    cancelPrepared();
    last_failure_ = IpoActivationResult::Idle;
    return finish(IpoActivationResult::AppliedVerified);
  }

  static bool sameStore(const IpoJournalReadResult& a, const IpoJournalReadResult& b) noexcept {
    if (a.status == IpoJournalStatus::NotFound)
      return b.status == IpoJournalStatus::NotFound;
    return a.status == IpoJournalStatus::Ok && b.status == IpoJournalStatus::Ok && a.stored &&
           b.stored && a.profile.kind == b.profile.kind &&
           a.profile.generation == b.profile.generation && a.stored_fingerprint_valid &&
           b.stored_fingerprint_valid && a.stored_record_fingerprint == b.stored_record_fingerprint;
  }
  void cancelPrepared() noexcept {
    staging_.cancel();
    preview_ = {};
    stored_preview_ = false;
  }
  IpoActivationResult finish(IpoActivationResult outcome) noexcept {
    last_ = outcome;
    return outcome;
  }

  IpoProfileNvsJournal& journal_;
  RuntimeScheduleProfileOwner& runtime_;
  IpoJournalReadResult& observed_store_;
  IpoActivationSafetyGate& gate_;
  IpoProfileStagingCoordinator staging_;
  IpoStagePreview preview_{};
  std::uint32_t expected_runtime_generation_{0U};
  std::uint32_t expected_runtime_hash_{0U};
  bool origin_mint_{true};
  bool origin_v2_{false};
  bool origin_neutral_{false};
  DurableIpoProfile verified_neutral_{};
  // Scratch belongs to the existing serialized static transaction owner.
  IpoJournalReadResult storage_before_{};
  NeutralClimateProfile storage_draft_{};
  DurableIpoProfile storage_candidate_{};
  EncodedIpoProfile storage_expected_{}, storage_check_{};
  std::uint32_t verified_neutral_crc_{};
  std::uint32_t verified_store_generation_{0U};
  std::uint32_t verified_store_crc_{0U};
  std::uint32_t verified_runtime_generation_{0U};
  std::uint32_t verified_runtime_hash_{0U};
  std::uint64_t boot_restore_started_{}, boot_restore_next_{};
  bool boot_restore_armed_{}, boot_restore_finished_{}, stored_preview_{};
  IpoActivationResult last_{IpoActivationResult::Idle};
  IpoActivationResult last_failure_{IpoActivationResult::Idle};
};

} // namespace growbox::app::climate_io::runtime::profile
