#include "IpoBoardAdmission.h"
#include "climate/output/control/OutputAutomationControl.h"
#include "climate/output/lifecycle/OutputRuntimeLifecycleControl.h"
#include "climate/runtime/admin/IpoAdminApi.h"
#include "climate/runtime/admin/OwnerProfileMailbox.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include <iostream>
#include <memory>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace runtime = growbox::app::climate_io::runtime;
namespace profile = growbox::app::climate_io::runtime::profile;
namespace ipo = growbox::ipo;

// Host-only adapter substitutes storage and JSON decoding; the test executes
// the real production transaction, wire validation, staging and RAM owner.
// No ESP-IDF, NVS partition, RF or physical output is touched.
namespace growbox::app::climate_io::runtime::profile {
struct FakeJournal {
  bool has_record{false};
  bool has_backup{false};
  DurableIpoProfile record{};
  DurableIpoProfile backup{};
  bool fail_after_switch{false};
  bool fail_rollback{false};
  bool falsify_crc{false};
  unsigned commits{0U};
  unsigned rollbacks{0U};
};
static FakeJournal fake{};

IpoJournalReadResult IpoProfileNvsJournal::load() noexcept {
  IpoJournalReadResult result{};
  if (!fake.has_record) {
    result.status = IpoJournalStatus::NotFound;
    return result;
  }
  result.status = IpoJournalStatus::Ok;
  result.stored = true;
  result.profile = fake.record;
  EncodedIpoProfile encoded{};
  assert(encodeIpoProfile(fake.record, encoded) == IpoProfileCodecStatus::Ok);
  result.stored_record_fingerprint = profileRecordFingerprint(encoded);
  if (fake.falsify_crc)
    result.stored_record_fingerprint ^= 1U;
  result.stored_fingerprint_valid = true;
  return result;
}

IpoJournalStatus IpoProfileNvsJournal::commit(const DurableIpoProfile& candidate,
                                              std::uint32_t expected_generation) noexcept {
  ++fake.commits;
  if (validateDurableIpoProfile(candidate) != IpoProfileCodecStatus::Ok)
    return IpoJournalStatus::InvalidCandidate;
  const std::uint32_t current = fake.has_record ? fake.record.generation : 0U;
  if (current != expected_generation || candidate.generation != current + 1U)
    return IpoJournalStatus::GenerationConflict;
  fake.backup = fake.record;
  fake.has_backup = fake.has_record;
  fake.record = candidate;
  fake.has_record = true;
  return fake.fail_after_switch ? IpoJournalStatus::WriteFailed : IpoJournalStatus::Ok;
}

IpoJournalStatus
IpoProfileNvsJournal::commitNeutralDraft(const NeutralClimateProfile& draft,
                                         std::uint32_t expected_generation) noexcept {
  ++fake.commits;
  const auto current = fake.has_record ? fake.record.generation : 0U;
  DurableIpoProfile candidate{};
  if (current != expected_generation || draft.source_generation != current ||
      !makeNeutralDraftRecord(draft, current + 1U, candidate))
    return IpoJournalStatus::GenerationConflict;
  fake.backup = fake.record;
  fake.has_backup = fake.has_record;
  fake.record = candidate;
  fake.has_record = true;
  return fake.fail_after_switch ? IpoJournalStatus::WriteFailed : IpoJournalStatus::Ok;
}

IpoJournalStatus IpoProfileNvsJournal::rollbackTo(std::uint32_t expected_current,
                                                  std::uint32_t previous) noexcept {
  ++fake.rollbacks;
  if (fake.fail_rollback)
    return IpoJournalStatus::WriteFailed;
  if (!fake.has_record || fake.record.generation != expected_current)
    return IpoJournalStatus::GenerationConflict;
  if (previous == 0U) {
    fake.has_record = false;
    fake.has_backup = false;
    fake.record = {};
    return IpoJournalStatus::Ok;
  }
  if (!fake.has_backup || fake.backup.generation != previous)
    return IpoJournalStatus::ReadbackFailed;
  fake.record = fake.backup;
  fake.has_backup = false;
  return IpoJournalStatus::Ok;
}

// A fixed, admitted typed candidate isolates activation state semantics from
// parser coverage; the real JSON decoder is qualified separately.
IpoJsonDecodeResult decodeIpoDeviceProfileJson(const char* json, std::size_t length,
                                               std::uint32_t generation,
                                               NeutralCompilation* neutral) noexcept {
  if (neutral)
    *neutral = {};
  IpoJsonDecodeResult result{};
  if (json == nullptr || length != 2U)
    return result;
  const bool dynamic = std::memcmp(json, "dy", 2U) == 0;
  if (!dynamic && std::memcmp(json, "ok", 2U) != 0)
    return result;
  result.profile.graph = ipo::makeCrowPanelMintReferenceGraph();
  result.profile.schedule = runtime::makeMintRuntimeScheduleProfile();
  result.profile.schedule.day.temperature_c = 26.0F;
  result.profile.generation = generation;
  result.status = IpoJsonStatus::Ok;
  result.admitted = true;
  if (neutral)
    *neutral = compileLegacyClimateProfile(result.profile);
  if (dynamic && neutral && neutral->valid()) {
    // Change an actual inventory ID, not merely a target. Legacy board
    // admission may reject; neutral compilation retains the inventory.
    auto& inv = neutral->profile.inventory;
    const auto prior = inv.devices[0].id;
    inv.devices[0].id = 91U;
    for (std::size_t i = 0; i < inv.signal_count; ++i)
      if (inv.signals[i].device_id == prior)
        inv.signals[i].device_id = 91U;
    for (std::size_t i = 0; i < inv.actuator_count; ++i)
      if (inv.actuators[i].device_id == prior)
        inv.actuators[i].device_id = 91U;
    *neutral = compileNeutralProfile(neutral->profile);
    result.admitted = false;
    result.status = IpoJsonStatus::UnsupportedBoard;
    result.profile = {};
  }
  return result;
}
void decodeIpoDeviceProfileJsonInto(const char* json, std::size_t length, std::uint32_t generation,
                                    IpoJsonDecodeResult& result,
                                    NeutralCompilation* neutral) noexcept {
  result = decodeIpoDeviceProfileJson(json, length, generation, neutral);
}
} // namespace growbox::app::climate_io::runtime::profile

namespace {
struct FakeGate final : profile::IpoActivationSafetyGate {
  bool authorized{true};
  unsigned fail_safe_at{0U};
  unsigned safe_calls{0U};
  unsigned begins{0U};
  unsigned ends{0U};
  unsigned locks{0U};
  bool begin(const profile::DurableIpoProfile&) noexcept override {
    ++begins;
    return authorized;
  }
  bool stillSafe() noexcept override {
    ++safe_calls;
    return fail_safe_at == 0U || fail_safe_at != safe_calls;
  }
  void emergencyLock() noexcept override {
    ++locks;
  }
  void end() noexcept override {
    ++ends;
  }
};

void reset() {
  profile::fake = {};
}

struct NeutralGate final : profile::IpoActivationSafetyGate {
  profile::DurableIpoProfile active{}, previous{};
  bool begun{}, fail_readback{}, fail_restore{}, locked{}, paused{true};
  bool boot_admitted{true}, identity_matches{true}, seal_allowed{true};
  bool pause_requested{};
  bool storedIdentityMatches(const profile::DurableIpoProfile&) const noexcept override {
    return identity_matches;
  }
  bool sealStoredIdentity(const profile::DurableIpoProfile&) noexcept override {
    if (seal_allowed)
      identity_matches = true;
    return seal_allowed;
  }
  bool quiesced() const noexcept override {
    return paused && !locked;
  }
  bool requestQuiesce(bool pause) noexcept override {
    pause_requested = pause;
    return true;
  }
  bool neutralRamSupported() const noexcept override {
    return true;
  }
  bool begin(const profile::DurableIpoProfile& candidate) noexcept override {
    previous = active;
    begun = boot_admitted && candidate.kind == profile::IpoStoredProfileKind::NeutralDraft;
    return begun;
  }
  bool stillSafe() noexcept override {
    return begun && !locked;
  }
  bool applyNeutral(const profile::DurableIpoProfile& candidate) noexcept override {
    if (!begun)
      return false;
    active = candidate;
    return true;
  }
  bool matchesNeutral(const profile::DurableIpoProfile& candidate) const noexcept override {
    if (fail_readback || locked || active.kind != candidate.kind)
      return false;
    profile::EncodedIpoProfile a{}, b{};
    return profile::encodeIpoProfile(active, a) == profile::IpoProfileCodecStatus::Ok &&
           profile::encodeIpoProfile(candidate, b) == profile::IpoProfileCodecStatus::Ok &&
           a.size == b.size && std::memcmp(a.bytes.data(), b.bytes.data(), a.size) == 0;
  }
  bool restoreNeutral() noexcept override {
    if (fail_restore)
      return false;
    active = previous;
    fail_readback = false;
    return true;
  }
  void emergencyLock() noexcept override {
    locked = true;
  }
  void end() noexcept override {
    begun = false;
  }
};

void testNeutralRamApply() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  const auto p = txn.preview("dy", 2U);
  assert(p.valid_candidate && p.neutral_compiled && !p.fixed_runtime_bindings_match);
  assert(p.base_generation == 0U && p.candidate_generation == 1U);
  assert(txn.activate(p.base_generation, p.candidate_crc32 ^ 1U) ==
         profile::IpoActivationResult::TokenConflict);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::AppliedVerified);
  const auto first = txn.readback();
  assert(first.active_is_neutral_ram && !first.active_is_builtin_mint &&
         !first.active_is_operator_v2 && !first.stored_record_valid);
  assert(first.active_neutral_fingerprint == p.candidate_crc32 &&
         first.active_ram_generation == 1U && gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 0U && profile::fake.rollbacks == 0U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::NotPrepared);
  const auto next = txn.preview("ok", 2U);
  assert(next.valid_candidate && next.base_generation == 1U);
  gate.fail_readback = true;
  assert(txn.activate(next.base_generation, next.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(txn.readback().active_is_neutral_ram &&
         txn.readback().active_neutral_fingerprint == first.active_neutral_fingerprint);
  assert(ram.generation() == 3U && gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 0U);
  const auto broken = txn.preview("ok", 2U);
  gate.fail_readback = gate.fail_restore = true;
  assert(txn.activate(broken.base_generation, broken.candidate_crc32) ==
         profile::IpoActivationResult::Quarantined);
  assert(gate.locked && !txn.readback().active_is_neutral_ram);
  assert(profile::fake.commits == 0U);
}

void testStoredBootRestoreUsesLiveGateAndIsSuperseded() {
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  auto token = txn.preview("dy", 2U);
  assert(txn.activate(token.base_generation, token.candidate_crc32) == Result::AppliedVerified);
  assert(txn.saveActiveNeutral() == Result::SavedVerified);
  assert(profile::fake.commits == 1U);
  runtime::RuntimeScheduleProfileOwner cold;
  auto cold_store = journal.load();
  NeutralGate cold_gate;
  cold_gate.boot_admitted = false;
  profile::IpoProfileActivationTransaction restored(journal, cold, cold_store, cold_gate, false);
  cold_gate.identity_matches = false;
  assert(!restored.previewStoredNeutral().valid_candidate);
  cold_gate.identity_matches = true;
  assert(restored.armStoredBootRestore(100U));
  assert(!restored.serviceStoredBootRestore(100U));
  assert(!restored.readback().active_is_neutral_ram && !restored.readback().active_is_builtin_mint);
  cold_gate.boot_admitted = true;
  cold_gate.identity_matches = false;
  assert(!restored.serviceStoredBootRestore(101U));
  assert(!restored.serviceStoredBootRestore(2100U));
  cold_gate.identity_matches = true;
  assert(restored.serviceStoredBootRestore(4100U));
  assert(restored.readback().active_is_neutral_ram);
  assert(!restored.serviceStoredBootRestore(6100U) && profile::fake.commits == 1U);
  runtime::RuntimeScheduleProfileOwner second;
  auto second_store = journal.load();
  NeutralGate second_gate;
  profile::IpoProfileActivationTransaction superseded(journal, second, second_store, second_gate);
  assert(superseded.armStoredBootRestore(10U));
  superseded.cancelStoredBootRestore();
  const auto manual = superseded.preview("ok", 2U);
  assert(!superseded.serviceStoredBootRestore(2010U));
  assert(superseded.activate(manual.base_generation, manual.candidate_crc32) ==
         Result::AppliedVerified);
  runtime::RuntimeScheduleProfileOwner expired;
  auto expired_store = journal.load();
  NeutralGate expired_gate;
  profile::IpoProfileActivationTransaction bounded(journal, expired, expired_store, expired_gate);
  assert(bounded.armStoredBootRestore(100U));
  assert(!bounded.serviceStoredBootRestore(120100U));
  assert(!bounded.armStoredBootRestore(120101U) && !bounded.readback().active_is_neutral_ram);
  assert(profile::fake.commits == 1U);
}

void testPanelApplyAndSave() {
  namespace admin = runtime::admin;
  using Operation = admin::IpoAdminOperation;
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  auto observed = journal.load();
  runtime::RuntimeScheduleProfileOwner ram;
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate, false);
  const admin::LocalRequestWindow live{100U, 17U};
  const auto read = [](const void* ctx) noexcept {
    return *static_cast<const admin::LocalRequestWindow*>(ctx);
  };
  admin::IpoAdminApi api(txn, read, &live);
  const auto preview = [&]() {
    const auto response = api.handle({Operation::Preview, "ok", 0U, 0U, 17U, 500U});
    assert(response.preview.valid_candidate);
    return admin::IpoAdminRequest{
        Operation::ActivateAndSave,       {},  response.preview.base_generation,
        response.preview.candidate_crc32, 17U, 500U};
  };
  gate.seal_allowed = false;
  const auto failed = api.handle(preview());
  assert(failed.operation_accepted && failed.result == Result::StorageFailed);
  assert(failed.readback.active_is_neutral_ram && failed.readback.stored_generation == 0U);
  assert(gate.pause_requested && profile::fake.commits == 0U);

  gate.seal_allowed = true;
  const auto request = preview();
  const auto saved = api.handle(request);
  assert(saved.operation_accepted && saved.result == Result::SavedVerified);
  assert(saved.readback.active_is_neutral_ram && saved.readback.stored_generation == 1U);
  assert(journal.load().profile.kind == profile::IpoStoredProfileKind::NeutralDraft);
  profile::EncodedIpoProfile record{};
  const auto current = api.handle({Operation::ReadSaved, {}, 0U, 0U, 17U, 500U}, &record);
  profile::DurableIpoProfile restored{};
  assert(current.operation_accepted);
  assert(profile::decodeIpoProfile(record.bytes.data(), record.size, restored) ==
         profile::IpoProfileCodecStatus::Ok);
  assert(restored.generation == 1U);
  const auto stale = api.handle({Operation::Preview, "ok", 0U, 0U, 17U, 500U});
  assert(stale.result == Result::GenerationConflict && !stale.preview.valid_candidate);
  assert(api.handle(request).status == admin::IpoAdminStatus::PreviewRequired);
  assert(profile::fake.commits == 1U);
}

void testNativeRejectsHistoricalStoredFormat() {
  namespace admin = runtime::admin;
  using Operation = admin::IpoAdminOperation;
  using Result = profile::IpoActivationResult;
  reset();
  profile::fake.has_record = true;
  profile::fake.record.graph = ipo::makeCrowPanelMintReferenceGraph();
  profile::fake.record.schedule = runtime::makeMintRuntimeScheduleProfile();
  profile::fake.record.generation = 7U;
  profile::IpoProfileNvsJournal journal;
  auto observed = journal.load();
  runtime::RuntimeScheduleProfileOwner ram;
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate, false);
  const admin::LocalRequestWindow live{100U, 17U};
  const auto read = [](const void* ctx) noexcept {
    return *static_cast<const admin::LocalRequestWindow*>(ctx);
  };
  admin::IpoAdminApi api(txn, read, &live);
  profile::EncodedIpoProfile record{};
  assert(!api.handle({Operation::ReadSaved, {}, 0U, 0U, 17U, 500U}, &record).operation_accepted);
  const auto preview = api.handle({Operation::Preview, "ok", 7U, 0U, 17U, 500U});
  assert(preview.result == Result::StorageFailed && !preview.preview.valid_candidate);
  const auto save = api.handle({Operation::ActivateAndSave, {}, 7U, 0U, 17U, 500U});
  assert(save.result == Result::StorageFailed && !save.operation_accepted);
  assert(!txn.armStoredBootRestore(100U));
  assert(profile::fake.commits == 0U && ram.generation() == 0U);
}

void testProfileMailboxKeepsRequestBodyUntilOwnerReturns() {
  namespace admin = runtime::admin;
  std::array<char, admin::kProfileHeaderBytes + 2U> wire{};
  wire[0] = static_cast<char>(admin::IpoAdminOperation::Preview);
  wire[9] = 'o';
  wire[10] = 'k';
  admin::IpoAdminRequest request{};
  assert(admin::decodeProfileRequest({wire.data(), wire.size()}, request));
  assert(request.body == "ok");
  assert(!admin::decodeProfileRequest({wire.data(), 8U}, request));
  request.service = 17U;
  request.deadline_ms = 300U;
  admin::OwnerProfileMailbox mailbox;
  const admin::LocalRequestWindow live{100U, 17U};
  assert(mailbox.idle() && mailbox.submit(request, live));
  assert(mailbox.queued());
  assert(mailbox.service([&] { return live; },
                         [&](const admin::IpoAdminRequest& current) {
                           mailbox.abandon();
                           assert(!mailbox.idle());
                           assert(!mailbox.submit(request, live));
                           assert(current.body == "ok");
                           return admin::IpoAdminResponse{admin::IpoAdminStatus::Handled};
                         }));
  admin::IpoAdminResponse response{};
  assert(mailbox.collect({100U, 18U}, response) == admin::OwnerOutputCollect::Rejected);
  assert(mailbox.idle());
}

void testNeutralDurableSaveAndQualifiedRestore() {
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  assert(txn.saveActiveNeutral() == Result::QualificationMissing);
  const auto p = txn.preview("dy", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) == Result::AppliedVerified);
  gate.paused = false;
  assert(txn.saveActiveNeutral() == Result::QualificationMissing && profile::fake.commits == 0U);
  gate.paused = true;
  gate.seal_allowed = false;
  assert(txn.saveActiveNeutral() == Result::StorageFailed && profile::fake.commits == 0U);
  gate.seal_allowed = true;
  assert(txn.saveActiveNeutral() == Result::SavedVerified);
  assert(txn.readback().stored_is_neutral_draft && txn.readback().stored_generation == 1U);
  assert(txn.saveActiveNeutral() == Result::SavedVerified && profile::fake.commits == 1U);
  const auto first = txn.readback();
  // Stored bytes alone do not activate the new boot or claim physical truth.
  runtime::RuntimeScheduleProfileOwner cold;
  auto cold_store = journal.load();
  NeutralGate cold_gate;
  profile::IpoProfileActivationTransaction restored(journal, cold, cold_store, cold_gate);
  assert(!restored.readback().active_is_neutral_ram && restored.readback().stored_generation == 1U);
  const auto token = restored.previewStoredNeutral();
  assert(token.valid_candidate && token.base_generation == 0U && token.candidate_generation == 1U);
  assert(restored.activate(token.base_generation, token.candidate_crc32) ==
         Result::AppliedVerified);
  assert(restored.readback().active_is_neutral_ram && cold_gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 1U);
  const auto next = txn.preview("ok", 2U);
  assert(txn.activate(next.base_generation, next.candidate_crc32) == Result::AppliedVerified);
  profile::fake.fail_after_switch = true;
  assert(txn.saveActiveNeutral() == Result::RolledBack);
  assert(txn.readback().stored_record_fingerprint == first.stored_record_fingerprint &&
         txn.readback().active_is_neutral_ram && txn.readback().active_ram_generation == 2U);
  profile::fake.fail_after_switch = false;
  assert(txn.saveActiveNeutral() == Result::SavedVerified);
  assert(txn.readback().stored_generation == 2U);
  gate.identity_matches = false;
  gate.seal_allowed = false;
  assert(txn.saveActiveNeutral() == Result::StorageFailed);
  assert(txn.readback().stored_generation == 2U);
  gate.seal_allowed = true;
  assert(txn.saveActiveNeutral() == Result::SavedVerified);
  assert(txn.readback().stored_generation == 3U);
  const auto commits = profile::fake.commits;
  assert(txn.saveActiveNeutral() == Result::SavedVerified && profile::fake.commits == commits);
}

void testClosedGateAndNoStoredEqualsActive() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  profile::ClosedIpoActivationGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(p.valid_candidate && p.status == profile::IpoStagingStatus::Prepared);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U && ram.generation() == 0U);
  const auto status = txn.readback();
  assert(status.active_is_builtin_mint && !status.active_is_operator_v2);
  assert(!status.stored_record_valid);
}

void testSuccessfulQualifiedApplyAndRebootSeparation() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::AppliedVerified);
  const auto status = txn.readback();
  assert(status.active_is_operator_v2 && !status.active_is_builtin_mint);
  assert(status.active_ram_generation == 1U && status.stored_generation == 1U);
  assert(status.stored_record_fingerprint == p.candidate_crc32);
  assert(ram.active().day.temperature_c == 26.0F);
  assert(gate.ends == 1U && gate.locks == 0U);

  // Reboot reads stored generation 1, but built-in Mint RAM is *not* replaced.
  runtime::RuntimeScheduleProfileOwner cold_boot_ram;
  auto cold_store = journal.load();
  profile::ClosedIpoActivationGate cold_gate;
  profile::IpoProfileActivationTransaction cold(journal, cold_boot_ram, cold_store, cold_gate);
  const auto cold_truth = cold.readback();
  assert(cold_truth.active_is_builtin_mint && !cold_truth.active_is_operator_v2);
  assert(cold_truth.stored_generation == 1U && cold_truth.active_ram_generation == 0U);
}

void testTokenAndGenerationConflictNoWrites() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32 ^ 1U) ==
         profile::IpoActivationResult::TokenConflict);
  assert(gate.begins == 0U && profile::fake.commits == 0U);
  runtime::RuntimeScheduleProfile edited = ram.active();
  edited.day.temperature_c = 25.0F;
  assert(ram.replaceValidated(edited, 0U));
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::GenerationConflict);
  assert(profile::fake.commits == 0U);
}

void testFailAfterStoredCommitRollsBackToEmpty() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  gate.fail_safe_at = 2U; // fails after NVS commit, before RAM apply
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(txn.lastFailure() == profile::IpoActivationResult::SafetyChanged);
  assert(ram.generation() == 0U && !profile::fake.has_record);
  assert(profile::fake.rollbacks == 1U && gate.locks == 0U);
  assert(txn.readback().active_is_builtin_mint);
}

void testFailAfterRamApplyRestoresBoth() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  gate.fail_safe_at = 3U; // fails after RAM apply, before final readback
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(ram.generation() == 2U && !profile::fake.has_record);
  assert(ram.active().day.temperature_c == 24.5F);
  assert(txn.readback().active_is_builtin_mint);
  assert(!txn.readback().active_is_operator_v2);
}

void testSafetyLostDuringFinalReadbackRollsBack() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  gate.fail_safe_at = 4U; // after final readback, before success
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(txn.lastFailure() == profile::IpoActivationResult::SafetyChanged);
  assert(ram.generation() == 2U && !profile::fake.has_record);
  assert(profile::fake.rollbacks == 1U && gate.ends == 1U);
  assert(txn.readback().active_is_builtin_mint && !txn.readback().active_is_operator_v2);
}

void testPowerLossSimulationAndCRCFailure() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  profile::fake.fail_after_switch = true;
  auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(txn.lastFailure() == profile::IpoActivationResult::StorageFailed);
  assert(!profile::fake.has_record && ram.generation() == 0U);

  profile::fake.fail_after_switch = false;
  profile::fake.falsify_crc = true;
  p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(txn.lastFailure() == profile::IpoActivationResult::ReadbackFailed);
  assert(!profile::fake.has_record && txn.readback().active_is_builtin_mint);
}

void testFailedRollbackQuarantinesOutputs() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  FakeGate gate;
  gate.fail_safe_at = 2U;
  profile::fake.fail_rollback = true;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::Quarantined);
  assert(gate.locks == 1U && gate.ends == 1U);
  assert(!txn.readback().active_is_operator_v2);
  assert(profile::fake.has_record && ram.generation() == 0U);
}

void testRollbackToPreviousGoodGeneration() {
  reset();
  profile::fake.has_record = true;
  profile::fake.record.graph = ipo::makeCrowPanelMintReferenceGraph();
  profile::fake.record.schedule = runtime::makeMintRuntimeScheduleProfile();
  profile::fake.record.generation = 7U;
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  const auto old_crc = observed.stored_record_fingerprint;
  FakeGate gate;
  gate.fail_safe_at = 3U;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  assert(p.base_generation == 7U);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(profile::fake.record.generation == 7U);
  assert(txn.readback().stored_record_fingerprint == old_crc);
  assert(txn.readback().active_is_builtin_mint);
}
namespace output = growbox::app::output;

// Host-only bridge: exercise the existing lifecycle and resolver, not a
// production authorization gate. Completed fake commands are NOT physical ACK.
struct LabTransport final : output::OutputTransport {
  unsigned calls{0U};
  output::TxResult send(const output::OutputCommand&) noexcept override {
    ++calls;
    return {output::TransportStatus::Completed, output::TransportError::None};
  }
};

struct LabLifecycleGate final : profile::IpoActivationSafetyGate {
  output::OutputPolicyConfig policy{output::makeSafeDefaultOutputPolicyConfig(1U, 2U, 3U)};
  output::OutputStateStore store{};
  output::OutputSupervisorResolverConfig bindings{};
  LabTransport transport{};
  output::OutputSupervisorLifecycle lifecycle{policy};
  std::unique_ptr<output::OutputLifecycleExecutor> executor;
  std::unique_ptr<output::OutputRuntimeLifecycleControl> control;
  std::unique_ptr<output::OutputAutomationControl> automation;
  std::uint64_t now{100U};
  bool synthetic_isolation{false};
  bool active{false};
  unsigned safe_calls{0U};
  unsigned fail_at{0U};
  unsigned locks{0U};
  unsigned ends{0U};

  LabLifecycleGate() {
    const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{1U, 2U,
                                                                                          3U};
    assert(store.configure(endpoints, 3U));
    bindings.endpoints[0] = {1U, nullptr};
    bindings.endpoints[1] = {2U, nullptr};
    bindings.endpoints[2] = {3U, nullptr};
    bindings.count = 3U;
    executor = std::make_unique<output::OutputLifecycleExecutor>(policy, lifecycle, transport,
                                                                 store, bindings);
    control = std::make_unique<output::OutputRuntimeLifecycleControl>(lifecycle, *executor);
    assert(control->valid() && control->beginBoot(now, {}));
    for (unsigned i = 0; i < 32U && control->transitionActive(); ++i)
      (void)control->tick(++now, {});
    assert(control->bootCompleted() && lifecycle.normalExecutionEnabled());
    automation = std::make_unique<output::OutputAutomationControl>(lifecycle, *executor);
    assert(automation->valid());
  }

  void disable(bool lamp_scheduled_on) {
    output::ScheduleIntent schedule{};
    assert(output::setEndpointIntent(schedule.endpoints[0], 2U, lamp_scheduled_on ? 1.0F : 0.0F));
    assert(automation->requestEnabled(false));
    for (unsigned i = 0; i < 32U && automation->transitionActive(); ++i)
      (void)automation->tick(++now, schedule, {});
    assert(!automation->transitionActive());
    assert(lifecycle.mode() == output::SupervisorMode::Disabled);
  }

  bool quiesced() const noexcept override {
    if (!synthetic_isolation || lifecycle.mode() != output::SupervisorMode::Disabled ||
        automation->transitionActive() || executor->active() ||
        executor->status() != output::OutputLifecycleExecutionStatus::Completed)
      return false;
    for (auto ep : {1U, 2U, 3U}) {
      const auto* state = store.find(ep);
      if (!state || !state->has_successful_command ||
          state->last_successful_command.state != output::BinaryOutputState::Off)
        return false;
    }
    return true;
  }

  bool begin(const profile::DurableIpoProfile&) noexcept override {
    active = quiesced();
    return active;
  }
  bool stillSafe() noexcept override {
    ++safe_calls;
    return active && quiesced() && safe_calls != fail_at;
  }
  void emergencyLock() noexcept override {
    ++locks;
    assert(control->requestFault(++now, {}));
    for (unsigned i = 0; i < 32U && control->transitionActive(); ++i)
      (void)control->tick(++now, {});
    assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
  }
  void end() noexcept override {
    ++ends;
    active = false; // never clear fault or re-enable automation
  }
};

void testLabLifecycleActivationBoundary() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  LabLifecycleGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  const auto p = txn.preview("ok", 2U);
  gate.synthetic_isolation = true;
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U);
  // AutomationOff may preserve the scheduled lamp; Disabled alone is not safe.
  gate.disable(true);
  assert(gate.store.find(2U)->last_successful_command.state == output::BinaryOutputState::On);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U && ram.generation() == 0U);

  // A separate fresh test fixture with a completed all-OFF plan.
  LabLifecycleGate safe;
  safe.disable(false);
  profile::IpoProfileActivationTransaction next(journal, ram, observed, safe);
  const auto q = next.preview("ok", 2U);
  assert(next.activate(q.base_generation, q.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U); // missing simulated isolation
  safe.synthetic_isolation = true;
  assert(safe.quiesced());
  safe.fail_at = 2U; // after storage write
  profile::fake.fail_rollback = true;
  assert(next.activate(q.base_generation, q.candidate_crc32) ==
         profile::IpoActivationResult::Quarantined);
  assert(safe.locks == 1U && safe.ends == 1U && !safe.active);
  assert(!safe.lifecycle.normalExecutionEnabled());
  assert(!safe.automation->requestEnabled(true));
  assert(!next.readback().active_is_operator_v2);
  assert(ram.generation() == 0U);
  output::OutputSupervisorResolver resolver(safe.bindings);
  output::OutputSupervisorCycleInput cycle{};
  cycle.mode = safe.lifecycle.mode();
  cycle.monotonic_ms = ++safe.now;
  assert(output::setEndpointIntent(cycle.control.endpoints[0], 3U, 1.0F));
  assert(output::setEndpointIntent(cycle.schedule.endpoints[0], 2U, 1.0F));
  assert(output::setEndpointIntent(cycle.manual.endpoints[0], 1U, 1.0F));
  output::OutputSupervisorResolution result{};
  assert(resolver.resolve(cycle, safe.store, result) && result.plan.size == 0U);
  // Independent hard safety remains higher priority than normal execution lock.
  assert(output::setSafetyConstraint(cycle.safety.endpoints[0], 1U,
                                     output::SafetyConstraint::ForceOn,
                                     output::OutputReason::ThermalSafety));
  assert(output::setSafetyConstraint(cycle.safety.endpoints[1], 2U,
                                     output::SafetyConstraint::ForceOff,
                                     output::OutputReason::ThermalSafety));
  assert(resolver.resolve(cycle, safe.store, result));
  assert(result.plan.size == 1U && result.plan.steps[0].endpoint == 1U &&
         result.plan.steps[0].source == output::OutputSource::Safety &&
         result.plan.steps[0].state == output::BinaryOutputState::On);
  for (auto ep : {1U, 2U, 3U}) {
    const auto* state = safe.store.find(ep);
    assert(state && state->physical.state == output::PhysicalOutputState::Unknown &&
           !state->physical.has_independent_feedback);
  }
}

} // namespace

int main() {
  testNeutralRamApply();
  testPanelApplyAndSave();
  testNativeRejectsHistoricalStoredFormat();
  testProfileMailboxKeepsRequestBodyUntilOwnerReturns();
  testNeutralDurableSaveAndQualifiedRestore();
  testStoredBootRestoreUsesLiveGateAndIsSuperseded();
  testClosedGateAndNoStoredEqualsActive();
  testSuccessfulQualifiedApplyAndRebootSeparation();
  testTokenAndGenerationConflictNoWrites();
  testFailAfterStoredCommitRollsBackToEmpty();
  testFailAfterRamApplyRestoresBoth();
  testSafetyLostDuringFinalReadbackRollsBack();
  testPowerLossSimulationAndCRCFailure();
  testFailedRollbackQuarantinesOutputs();
  testRollbackToPreviousGoodGeneration();
  testLabLifecycleActivationBoundary();
  std::cout << "TL05_LIFECYCLE_GATE_PASS\n";
  return 0;
}
