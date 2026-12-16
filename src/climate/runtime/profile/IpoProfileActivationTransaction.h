#pragma once

#include "climate/runtime/profile/IpoProfileJsonDecode.h"
#include "climate/runtime/profile/IpoProfileNvsJournal.h"
#include "climate/runtime/profile/IpoProfileReadback.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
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
  virtual bool configureShellyIdentity(std::string_view) noexcept {
    return false;
  }
  virtual bool automationRequested() const noexcept {
    return false;
  }
  virtual bool faultLocked() const noexcept {
    return false;
  }
  virtual bool requestQuiesce(bool) noexcept {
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
  GenerationConflict = 4,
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
        origin_mint_(starts_with_mint) {}

  // The complete candidate is validated and applied by one serialized owner.
  // No prepared request or token survives this call.
  IpoActivationResult applyAndSave(const char* json, std::size_t length,
                                   std::uint32_t expected_generation,
                                   bool (*admitted)(const void*) noexcept = nullptr,
                                   const void* admission_context = nullptr,
                                   NeutralCompilation* neutral = nullptr) noexcept {
    const auto authorized = [&]() noexcept { return !admitted || admitted(admission_context); };
    if (!authorized())
      return finish(IpoActivationResult::QualificationMissing);
    if (observed_store_.status != IpoJournalStatus::NotFound &&
        (observed_store_.status != IpoJournalStatus::Ok || !observed_store_.stored ||
         !observed_store_.stored_fingerprint_valid ||
         observed_store_.profile.kind != IpoStoredProfileKind::NeutralDraft)) {
      last_failure_ = IpoActivationResult::Idle;
      return finish(IpoActivationResult::StorageFailed);
    }
    const auto stored_generation =
        observed_store_.status == IpoJournalStatus::Ok ? observed_store_.profile.generation : 0U;
    if (expected_generation != stored_generation) {
      last_failure_ = IpoActivationResult::Idle;
      return finish(IpoActivationResult::GenerationConflict);
    }
    if (neutral)
      *neutral = {};
    const auto generation = runtime_.generation();
    const auto hash = runtimeScheduleFingerprint(runtime_.active());
    if (generation == std::numeric_limits<std::uint32_t>::max())
      return finish(IpoActivationResult::GenerationConflict);
    auto& compilation = neutral ? *neutral : compilation_scratch_;
    decodeIpoDeviceProfileJsonInto(json, length, generation + 1U, decoded_scratch_, &compilation);
    if (decoded_scratch_.status != IpoJsonStatus::Ok || !compilation.valid() ||
        !encodeCandidate(compilation.profile, generation))
      return finish(IpoActivationResult::InvalidCandidate);
    if (runtime_.generation() != generation ||
        runtimeScheduleFingerprint(runtime_.active()) != hash)
      return finish(IpoActivationResult::GenerationConflict);
    cancelStoredBootRestore();
    return activateNeutral(storage_candidate_, profileRecordFingerprint(storage_expected_),
                           generation, hash, authorized, &expected_generation);
  }

  // Restore the durable profile at boot; operator changes supersede restoration.
  bool armStoredBootRestore(std::uint64_t now) noexcept {
    if (boot_restore_armed_ || boot_restore_finished_ || runtime_.generation() != 0U ||
        !gate_.neutralRamSupported() || observed_store_.status != IpoJournalStatus::Ok ||
        !observed_store_.stored || !observed_store_.stored_fingerprint_valid ||
        observed_store_.profile.kind != IpoStoredProfileKind::NeutralDraft)
      return false;
    boot_restore_armed_ = true;
    boot_restore_started_ = now;
    boot_restore_next_ = now;
    return true;
  }
  void cancelStoredBootRestore() noexcept {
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
    const auto result = restoreStored();
    if (result == IpoActivationResult::QualificationMissing)
      return false;
    cancelStoredBootRestore();
    return result == IpoActivationResult::AppliedVerified;
  }
  bool configureShellyIdentity(std::string_view body) noexcept {
    return gate_.configureShellyIdentity(body);
  }

  bool requestQuiesce(bool pause) noexcept {
    return gate_.requestQuiesce(pause);
  }

  // Observer truth is derived from actual RAM and NVS evidence. A stored
  // record alone cannot establish active configuration, even after reboot.
  IpoProfileReadback readback() const noexcept {
    IpoProfileReadback out = buildIpoProfileReadback(runtime_, observed_store_);
    out.runtime_quiesced = gate_.quiesced();
    out.automation_requested = gate_.automationRequested();
    out.fault_locked = gate_.faultLocked();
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
        !out.active_is_neutral_ram && origin_mint_ &&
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

private:
  template <typename Authorized, typename Safe>
  IpoActivationResult persistNeutral(const DurableIpoProfile& active, const Authorized& authorized,
                                     const Safe& safe,
                                     const std::uint32_t* expected_generation) noexcept {
    auto& before = storage_before_;
    before = journal_.load();
    observed_store_ = before;
    if (before.status != IpoJournalStatus::Ok && before.status != IpoJournalStatus::NotFound)
      return finish(IpoActivationResult::StorageFailed);
    const auto old_generation =
        before.status == IpoJournalStatus::Ok ? before.profile.generation : 0U;
    if ((expected_generation && old_generation != *expected_generation) ||
        old_generation == std::numeric_limits<std::uint32_t>::max())
      return finish(IpoActivationResult::GenerationConflict);
    auto& draft = storage_draft_;
    if (!restoreNeutralDraft(active, draft))
      return finish(IpoActivationResult::InvalidCandidate);
    draft.source_generation = old_generation;
    auto& candidate = decoded_scratch_.profile;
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
        if (!authorized() || !safe())
          return finish(IpoActivationResult::SafetyChanged);
        last_failure_ = IpoActivationResult::Idle;
        return finish(IpoActivationResult::SavedVerified);
      }
    }
    if (!authorized() || !safe())
      return finish(IpoActivationResult::SafetyChanged);
    // Seal the successor before flipping the journal selector. A power cut
    // leaves either the old matching pair or a new matching pair; no stale
    // seal may authorize a different generation/profile/device.
    if (!gate_.sealStoredIdentity(candidate))
      return finish(IpoActivationResult::StorageFailed);
    if (!authorized() || !safe())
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
    if (status == IpoJournalStatus::Ok && matches && authorized() && safe() &&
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
    // An unverified journal rollback cannot authorize a successful transaction.
    return finish(restored ? IpoActivationResult::RolledBack : IpoActivationResult::Quarantined);
  }

  template <typename Authorized>
  IpoActivationResult activateNeutral(const DurableIpoProfile& candidate,
                                      std::uint32_t candidate_crc, std::uint32_t base_generation,
                                      std::uint32_t base_hash, const Authorized& authorized,
                                      const std::uint32_t* save_generation = nullptr) noexcept {
    if (!gate_.neutralRamSupported())
      return finish(IpoActivationResult::QualificationMissing);
    if (candidate.kind != IpoStoredProfileKind::NeutralDraft ||
        candidate.generation != base_generation + 1U ||
        validateIpoStoredRecord(candidate) != IpoProfileCodecStatus::Ok) {

      return finish(IpoActivationResult::InvalidCandidate);
    }
    if (!authorized() ||
        !(boot_restore_armed_ ? gate_.beginStoredBoot(candidate) : gate_.begin(candidate)))
      return finish(IpoActivationResult::QualificationMissing);

    const auto previous_schedule = runtime_.active();
    const auto& previous_neutral = verified_neutral_;
    const bool prior_neutral = origin_neutral_;
    const bool prior_mint = origin_mint_;
    const auto previous_crc = verified_neutral_crc_;
    const auto unchanged = [&]() noexcept {
      return runtime_.generation() == base_generation &&
             runtimeScheduleFingerprint(runtime_.active()) == base_hash;
    };
    if (!unchanged() || !authorized() || !gate_.stillSafe()) {
      gate_.end();

      return finish(IpoActivationResult::SafetyChanged);
    }
    const auto rollback = [&](IpoActivationResult reason, bool schedule_changed,
                              bool uncertain_store = false) noexcept {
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
      if (!restored || uncertain_store) {
        origin_mint_ = origin_neutral_ = false;
        gate_.emergencyLock();
        gate_.end();

        return finish(IpoActivationResult::Quarantined);
      }
      origin_mint_ = prior_mint;
      origin_neutral_ = prior_neutral;
      verified_neutral_crc_ = previous_crc;
      verified_runtime_generation_ = runtime_.generation();
      verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
      gate_.end();

      return finish(IpoActivationResult::RolledBack);
    };

    // Keep the supervisor quiesced until both RAM and durable storage are verified.
    if (!gate_.applyNeutral(candidate))
      return rollback(IpoActivationResult::RuntimeApplyFailed, false);
    if (!authorized() || !gate_.stillSafe() || !unchanged())
      return rollback(IpoActivationResult::SafetyChanged, false);
    if (!runtime_.replaceValidated(candidate.schedule, base_generation))
      return rollback(IpoActivationResult::RuntimeApplyFailed, false);
    if (!gate_.matchesNeutral(candidate) || runtime_.generation() != candidate.generation ||
        runtimeScheduleFingerprint(runtime_.active()) !=
            runtimeScheduleFingerprint(candidate.schedule))
      return rollback(IpoActivationResult::ReadbackFailed, true);
    if (!authorized() || !gate_.stillSafe())
      return rollback(IpoActivationResult::SafetyChanged, true);
    if (save_generation) {
      const auto persisted = persistNeutral(
          candidate, authorized, [&]() noexcept { return gate_.stillSafe(); }, save_generation);
      if (persisted != IpoActivationResult::SavedVerified) {
        const auto reason = persisted == IpoActivationResult::RolledBack ||
                                    persisted == IpoActivationResult::Quarantined
                                ? last_failure_
                                : persisted;
        return rollback(reason, true, persisted == IpoActivationResult::Quarantined);
      }
    }
    origin_mint_ = false;
    origin_neutral_ = true;
    verified_neutral_ = candidate;
    verified_neutral_crc_ = candidate_crc;
    verified_runtime_generation_ = runtime_.generation();
    verified_runtime_hash_ = runtimeScheduleFingerprint(runtime_.active());
    gate_.end();

    last_failure_ = IpoActivationResult::Idle;
    return finish(save_generation ? IpoActivationResult::SavedVerified
                                  : IpoActivationResult::AppliedVerified);
  }

  static bool sameStore(const IpoJournalReadResult& a, const IpoJournalReadResult& b) noexcept {
    if (a.status == IpoJournalStatus::NotFound)
      return b.status == IpoJournalStatus::NotFound;
    return a.status == IpoJournalStatus::Ok && b.status == IpoJournalStatus::Ok && a.stored &&
           b.stored && a.profile.kind == b.profile.kind &&
           a.profile.generation == b.profile.generation && a.stored_fingerprint_valid &&
           b.stored_fingerprint_valid && a.stored_record_fingerprint == b.stored_record_fingerprint;
  }
  // Boot consumes the current validated journal record on the serialized owner.
  // No staged token crosses the boot boundary; physical admission remains independent.
  IpoActivationResult restoreStored() noexcept {

    observed_store_ = journal_.load();
    if (runtime_.generation() != 0U || observed_store_.status != IpoJournalStatus::Ok ||
        !observed_store_.stored || !observed_store_.stored_fingerprint_valid ||
        observed_store_.profile.kind != IpoStoredProfileKind::NeutralDraft ||
        !gate_.storedIdentityMatches(observed_store_.profile))
      return finish(IpoActivationResult::QualificationMissing);
    if (!restoreNeutralDraft(observed_store_.profile, storage_draft_))
      return finish(IpoActivationResult::InvalidCandidate);
    const auto generation = runtime_.generation();
    if (!encodeCandidate(storage_draft_, generation))
      return finish(IpoActivationResult::InvalidCandidate);
    return activateNeutral(storage_candidate_, profileRecordFingerprint(storage_expected_),
                           generation, runtimeScheduleFingerprint(runtime_.active()),
                           []() noexcept { return true; });
  }

  bool encodeCandidate(const NeutralClimateProfile& draft, std::uint32_t generation) noexcept {
    return makeNeutralDraftRecord(draft, generation + 1U, storage_candidate_) &&
           encodeIpoProfile(storage_candidate_, storage_expected_) == IpoProfileCodecStatus::Ok;
  }
  IpoActivationResult finish(IpoActivationResult outcome) noexcept {
    last_ = outcome;
    return outcome;
  }

  IpoProfileNvsJournal& journal_;
  RuntimeScheduleProfileOwner& runtime_;
  IpoJournalReadResult& observed_store_;
  IpoActivationSafetyGate& gate_;
  NeutralCompilation compilation_scratch_{};
  IpoJsonDecodeResult decoded_scratch_{};
  bool origin_mint_{true};
  bool origin_neutral_{false};
  DurableIpoProfile verified_neutral_{};
  // Scratch belongs to the existing serialized static transaction owner.
  IpoJournalReadResult storage_before_{};
  NeutralClimateProfile storage_draft_{};
  DurableIpoProfile storage_candidate_{};
  EncodedIpoProfile storage_expected_{}, storage_check_{};
  std::uint32_t verified_neutral_crc_{};
  std::uint32_t verified_runtime_generation_{0U};
  std::uint32_t verified_runtime_hash_{0U};
  std::uint64_t boot_restore_started_{}, boot_restore_next_{};
  bool boot_restore_armed_{}, boot_restore_finished_{};
  IpoActivationResult last_{IpoActivationResult::Idle};
  IpoActivationResult last_failure_{IpoActivationResult::Idle};
};

} // namespace growbox::app::climate_io::runtime::profile
