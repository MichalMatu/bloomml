#include "IpoBoardAdmission.h"
#include "climate/output/lifecycle/OutputRuntimeLifecycleControl.h"
#include "climate/runtime/admin/IpoAdminApi.h"
#include "climate/runtime/admin/OwnerMailbox.h"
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
  if (fake.record.kind != IpoStoredProfileKind::NeutralDraft) {
    result.status = IpoJournalStatus::Corrupt;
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
  if (neutral)
    *neutral = compileLegacyClimateProfile(result.profile);
  if (dynamic && neutral && neutral->valid()) {
    // Change an actual inventory ID, not merely a target.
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
void reset() {
  profile::fake = {};
}

struct NeutralGate final : profile::IpoActivationSafetyGate {
  profile::DurableIpoProfile active{}, previous{};
  bool begun{}, fail_readback{}, fail_restore{}, locked{}, paused{true};
  bool boot_admitted{true}, identity_matches{true}, seal_allowed{true};
  bool pause_requested{};
  unsigned safe_calls{}, fail_safe_at{};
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
    safe_calls = 0U;
    begun =
        paused && boot_admitted && candidate.kind == profile::IpoStoredProfileKind::NeutralDraft;
    return begun;
  }
  bool stillSafe() noexcept override {
    return begun && !locked && ++safe_calls != fail_safe_at;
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
  assert(txn.applyAndSave("xx", 2U, txn.readback().stored_generation) ==
         profile::IpoActivationResult::InvalidCandidate);
  assert(ram.generation() == 0U && !gate.begun);
  assert(txn.applyAndSave("dy", 2U, 0U) == profile::IpoActivationResult::SavedVerified);
  const auto first = txn.readback();
  assert(first.active_is_neutral_ram && !first.active_is_builtin_mint && first.stored_record_valid);
  assert(first.active_neutral_fingerprint != 0U && first.active_ram_generation == 1U &&
         gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 1U && profile::fake.rollbacks == 0U);
  const auto before_stale = ram.generation();
  const auto before_stale_safety_calls = gate.safe_calls;
  assert(txn.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::GenerationConflict);
  assert(ram.generation() == before_stale && gate.safe_calls == before_stale_safety_calls &&
         profile::fake.commits == 1U && profile::fake.rollbacks == 0U);
  assert(txn.applyAndSave("xx", 2U, txn.readback().stored_generation) ==
         profile::IpoActivationResult::InvalidCandidate);
  assert(ram.generation() == 1U);
  gate.fail_readback = true;
  assert(txn.applyAndSave("ok", 2U, 1U) == profile::IpoActivationResult::RolledBack);
  assert(txn.readback().active_is_neutral_ram &&
         txn.readback().active_neutral_fingerprint == first.active_neutral_fingerprint);
  assert(ram.generation() == 3U && gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 1U);
  gate.fail_readback = gate.fail_restore = true;
  assert(txn.applyAndSave("ok", 2U, 1U) == profile::IpoActivationResult::Quarantined);
  assert(gate.locked && !txn.readback().active_is_neutral_ram);
  assert(profile::fake.commits == 1U);
}

void testStoredBootRestoreUsesLiveGateAndIsSuperseded() {
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  assert(txn.applyAndSave("dy", 2U, 0U) == Result::SavedVerified);
  assert(profile::fake.commits == 1U);
  runtime::RuntimeScheduleProfileOwner cold;
  auto cold_store = journal.load();
  NeutralGate cold_gate;
  cold_gate.boot_admitted = false;
  profile::IpoProfileActivationTransaction restored(journal, cold, cold_store, cold_gate, false);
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
  assert(!superseded.serviceStoredBootRestore(2010U));
  assert(superseded.applyAndSave("ok", 2U, 1U) == Result::SavedVerified);
  runtime::RuntimeScheduleProfileOwner expired;
  auto expired_store = journal.load();
  NeutralGate expired_gate;
  profile::IpoProfileActivationTransaction bounded(journal, expired, expired_store, expired_gate);
  assert(bounded.armStoredBootRestore(100U));
  assert(!bounded.serviceStoredBootRestore(120100U));
  assert(!bounded.armStoredBootRestore(120101U) && !bounded.readback().active_is_neutral_ram);
  assert(profile::fake.commits == 2U);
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
  const admin::IpoAdminRequest request{Operation::ActivateAndSave, "ok", 0U, 17U, 500U};
  gate.seal_allowed = false;
  const auto failed = api.handle(request);
  assert(!failed.operation_accepted && failed.result == Result::RolledBack);
  assert(failed.failure == Result::StorageFailed);
  assert(!failed.readback.active_is_neutral_ram && failed.readback.stored_generation == 0U);
  assert(profile::fake.commits == 0U);

  gate.seal_allowed = true;
  const auto saved = api.handle(request);
  assert(saved.operation_accepted && saved.result == Result::SavedVerified);
  assert(saved.readback.active_is_neutral_ram && saved.readback.stored_generation == 1U);
  assert(journal.load().profile.kind == profile::IpoStoredProfileKind::NeutralDraft);
  profile::EncodedIpoProfile record{};
  const auto current = api.handle({Operation::ReadSaved, {}, 0U, 17U, 500U}, &record);
  profile::DurableIpoProfile restored{};
  assert(current.operation_accepted);
  assert(profile::decodeIpoProfile(record.bytes.data(), record.size, restored) ==
         profile::IpoProfileCodecStatus::Ok);
  assert(restored.generation == 1U);
  const auto stale = api.handle({Operation::ActivateAndSave, "ok", 0U, 17U, 500U});
  assert(stale.result == Result::GenerationConflict && !stale.operation_accepted);
  assert(api.handle(request).result == Result::GenerationConflict);
  assert(profile::fake.commits == 1U);
  const auto original = txn.readback();
  const admin::IpoAdminRequest change{Operation::ActivateAndSave, "dy", 1U, 17U, 500U};
  profile::fake.fail_after_switch = true;
  const auto rolled = api.handle(change);
  assert(!rolled.operation_accepted && rolled.result == Result::RolledBack);
  assert(rolled.readback.active_is_neutral_ram &&
         rolled.readback.active_neutral_fingerprint == original.active_neutral_fingerprint &&
         rolled.readback.stored_record_fingerprint == original.stored_record_fingerprint);
  assert(journal.load().profile.generation == 1U);
  profile::fake.fail_rollback = true;
  const auto uncertain = api.handle(change);
  assert(!uncertain.operation_accepted && uncertain.result == Result::Quarantined);
  assert(gate.locked && !uncertain.readback.active_is_neutral_ram);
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
  assert(!api.handle({Operation::ReadSaved, {}, 0U, 17U, 500U}, &record).operation_accepted);
  const auto preview = api.handle({Operation::ActivateAndSave, "ok", 7U, 17U, 500U});
  assert(preview.result == Result::StorageFailed && !preview.operation_accepted);
  const auto save = api.handle({Operation::ActivateAndSave, "ok", 7U, 17U, 500U});
  assert(save.result == Result::StorageFailed && !save.operation_accepted);
  assert(!txn.armStoredBootRestore(100U));
  assert(profile::fake.commits == 0U && ram.generation() == 0U);
}

void testProfileMailboxKeepsRequestBodyUntilOwnerReturns() {
  namespace admin = runtime::admin;
  std::array<char, admin::kProfileHeaderBytes + 2U> wire{};
  wire[0] = static_cast<char>(admin::IpoAdminOperation::ActivateAndSave);
  wire[admin::kProfileHeaderBytes] = 'o';
  wire[admin::kProfileHeaderBytes + 1U] = 'k';
  admin::IpoAdminRequest request{};
  assert(admin::decodeProfileRequest({wire.data(), wire.size()}, request));
  assert(request.body == "ok");
  assert(!admin::decodeProfileRequest({wire.data(), admin::kProfileHeaderBytes - 1U}, request));
  wire[0] = 1; // Removed preview operation must be rejected.
  assert(!admin::decodeProfileRequest({wire.data(), wire.size()}, request));
  wire[0] = static_cast<char>(admin::IpoAdminOperation::ActivateAndSave);
  assert(admin::decodeProfileRequest({wire.data(), wire.size()}, request));
  request.service = 17U;
  request.deadline_ms = 300U;
  admin::OwnerMailbox mailbox;
  const admin::LocalRequestWindow live{100U, 17U};
  assert(mailbox.idle() && mailbox.submit(request, live));
  assert(mailbox.queued());
  growbox::app::output::OwnerOutputCommand output_command{};
  output_command.deadline_ms = 300U;
  assert(!mailbox.submit(output_command, 17U, 100U));
  assert(mailbox.service([&] { return live; },
                         [&](const admin::IpoAdminRequest& current) {
                           mailbox.abandon();
                           assert(!mailbox.idle());
                           assert(!mailbox.submit(request, live));
                           assert(!mailbox.submit(output_command, 17U, 100U));
                           assert(current.body == "ok");
                           return admin::IpoAdminResponse{admin::IpoAdminStatus::Handled};
                         }));
  admin::IpoAdminResponse response{};
  assert(mailbox.collect({100U, 18U}, response) == admin::OwnerOutputCollect::Rejected);
  assert(mailbox.idle());
  assert(mailbox.submit(output_command, 17U, 100U));
  assert(!mailbox.submit(request, live));
  assert(mailbox.cancelQueued() && mailbox.idle());
}

void testNeutralDurableSaveAndQualifiedRestore() {
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  gate.paused = false;
  assert(txn.applyAndSave("dy", 2U, 0U) == Result::QualificationMissing);
  assert(profile::fake.commits == 0U);
  gate.paused = true;
  gate.seal_allowed = false;
  assert(txn.applyAndSave("dy", 2U, 0U) == Result::RolledBack);
  assert(profile::fake.commits == 0U && !txn.readback().active_is_neutral_ram);
  gate.seal_allowed = true;
  assert(txn.applyAndSave("dy", 2U, 0U) == Result::SavedVerified);
  assert(txn.readback().stored_is_neutral_draft && txn.readback().stored_generation == 1U);
  assert(txn.applyAndSave("dy", 2U, 1U) == Result::SavedVerified && profile::fake.commits == 1U);
  const auto first = txn.readback();
  runtime::RuntimeScheduleProfileOwner cold;
  auto cold_store = journal.load();
  NeutralGate cold_gate;
  profile::IpoProfileActivationTransaction restored(journal, cold, cold_store, cold_gate);
  assert(!restored.readback().active_is_neutral_ram && restored.readback().stored_generation == 1U);
  assert(restored.armStoredBootRestore(100U));
  assert(restored.serviceStoredBootRestore(100U));
  assert(restored.readback().active_ram_generation == 1U);
  assert(restored.readback().active_is_neutral_ram && cold_gate.active.graph.devices[0].id == 91U);
  assert(profile::fake.commits == 1U);
  profile::fake.fail_after_switch = true;
  assert(txn.applyAndSave("ok", 2U, 1U) == Result::RolledBack);
  assert(txn.readback().stored_record_fingerprint == first.stored_record_fingerprint &&
         txn.readback().active_is_neutral_ram &&
         txn.readback().active_neutral_fingerprint == first.active_neutral_fingerprint);
  profile::fake.fail_after_switch = false;
  assert(txn.applyAndSave("ok", 2U, 1U) == Result::SavedVerified);
  assert(txn.readback().stored_generation == 2U);
  const auto second = txn.readback();
  gate.identity_matches = false;
  gate.seal_allowed = false;
  assert(txn.applyAndSave("ok", 2U, 2U) == Result::RolledBack);
  assert(txn.readback().stored_generation == 2U &&
         txn.readback().active_neutral_fingerprint == second.active_neutral_fingerprint);
  gate.seal_allowed = true;
  assert(txn.applyAndSave("ok", 2U, 2U) == Result::SavedVerified);
  assert(txn.readback().stored_generation == 3U);
  const auto commits = profile::fake.commits;
  assert(txn.applyAndSave("ok", 2U, 3U) == Result::SavedVerified &&
         profile::fake.commits == commits);
}

void testClosedGateAndNoStoredEqualsActive() {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto observed = journal.load();
  profile::ClosedIpoActivationGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  assert(txn.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U && ram.generation() == 0U);
  const auto status = txn.readback();
  assert(status.active_is_builtin_mint && !status.active_is_neutral_ram);
  assert(!status.stored_record_valid);
}

void testCurrentGenerationConflictAndFinalSafety() {
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  NeutralGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate, false);
  auto edited = ram.active();
  edited.day.temperature_c = 25.0F;
  assert(ram.replaceValidated(edited, 0U));
  assert(!ram.replaceValidated(edited, 0U));
  assert(!gate.begun && profile::fake.commits == 0U);
  gate.fail_safe_at = 3U;
  const auto before_hash = runtime::runtimeScheduleFingerprint(ram.active());
  assert(txn.applyAndSave("ok", 2U, 0U) == Result::RolledBack);
  assert(txn.lastFailure() == Result::SafetyChanged);
  assert(runtime::runtimeScheduleFingerprint(ram.active()) == before_hash);
  assert(!txn.readback().active_is_neutral_ram && profile::fake.commits == 0U);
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
      (void)control->tick(++now, {}, {});
    assert(control->bootCompleted() && lifecycle.normalExecutionEnabled());
  }

  void disable(bool lamp_scheduled_on) {
    output::ScheduleIntent schedule{};
    assert(output::setEndpointIntent(schedule.endpoints[0], 2U, lamp_scheduled_on ? 1.0F : 0.0F));
    assert(control->requestEnabled(false));
    for (unsigned i = 0; i < 32U && control->transitionActive(); ++i)
      (void)control->tick(++now, schedule, {});
    assert(!control->transitionActive());
    assert(lifecycle.mode() == output::SupervisorMode::Disabled);
  }

  bool quiesced() const noexcept override {
    if (!synthetic_isolation || lifecycle.mode() != output::SupervisorMode::Disabled ||
        control->transitionActive() || executor->active() ||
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

  bool neutralRamSupported() const noexcept override {
    return true;
  }
  bool applyNeutral(const profile::DurableIpoProfile&) noexcept override {
    return active;
  }
  bool restoreNeutral() noexcept override {
    return false;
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
      (void)control->tick(++now, {}, {});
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
  gate.synthetic_isolation = true;
  assert(txn.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U);
  // AutomationOff may preserve the scheduled lamp; Disabled alone is not safe.
  gate.disable(true);
  assert(gate.store.find(2U)->last_successful_command.state == output::BinaryOutputState::On);
  assert(txn.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U && ram.generation() == 0U);

  // A separate fresh test fixture with a completed all-OFF plan.
  LabLifecycleGate safe;
  safe.disable(false);
  profile::IpoProfileActivationTransaction next(journal, ram, observed, safe);
  assert(next.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::QualificationMissing);
  assert(profile::fake.commits == 0U); // missing simulated isolation
  safe.synthetic_isolation = true;
  assert(safe.quiesced());
  safe.fail_at = 2U; // after current inventory apply; recovery fails
  assert(next.applyAndSave("ok", 2U, 0U) == profile::IpoActivationResult::Quarantined);
  assert(safe.locks == 1U && safe.ends == 1U && !safe.active);
  assert(!safe.lifecycle.normalExecutionEnabled());
  assert(!safe.control->requestEnabled(true));
  assert(!next.readback().active_is_neutral_ram);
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
  testCurrentGenerationConflictAndFinalSafety();
  testLabLifecycleActivationBoundary();
  std::cout << "TL05_LIFECYCLE_GATE_PASS\n";
  return 0;
}
