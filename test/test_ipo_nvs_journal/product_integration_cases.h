#pragma once

#include "climate/ClimatePolicy.h"
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/runtime/admin/IpoAdminApi.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include "climate/runtime/profile/NeutralClimateProjection.h"
#include <cJSON.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>

namespace {
std::string productSubset(const std::string& full, bool minimal) {
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(full.c_str()), cJSON_Delete);
  assert(root);
  const auto item = [&](const char* name) {
    auto* value = cJSON_GetObjectItemCaseSensitive(root.get(), name);
    assert(value);
    return value;
  };
  if (minimal) {
    for (int i = 2; i >= 1; --i)
      cJSON_DeleteItemFromArray(item("actuators"), i);
    cJSON_DeleteItemFromArray(item("processes"), 2);
    cJSON_DeleteItemFromArray(item("processes"), 1);
    for (int i = 3; i >= 1; --i)
      cJSON_DeleteItemFromArray(item("links"), i);
    for (int i = 5; i >= 1; --i)
      cJSON_DeleteItemFromArray(item("signals"), i);
  } else {
    cJSON_DeleteItemFromArray(item("actuators"), 1);
    cJSON_DeleteItemFromArray(item("processes"), 2);
    cJSON_DeleteItemFromArray(item("links"), 3);
    cJSON_DeleteItemFromArray(item("signals"), 4);
    cJSON_DeleteItemFromArray(item("signals"), 3);
  }
  char* text = cJSON_PrintUnformatted(root.get());
  assert(text);
  std::string json(text);
  cJSON_free(text);
  return json;
}

// Test-only adapter never sends any request; composition and feasibility are
// evaluated without constructing an output owner or touching hardware.
class ProductNoSend final : public growbox::app::output::OutputTransport {
public:
  growbox::app::output::TxResult
  send(const growbox::app::output::OutputCommand&) noexcept override {
    assert(false && "profile preparation must not issue transport requests");
    return {growbox::app::output::TransportStatus::NotAttempted,
            growbox::app::output::TransportError::Unavailable};
  }
};

void testGoalEvidence(const profile::NeutralCompilation& compiled, bool minimal) {
  namespace ipo = growbox::ipo;
  namespace climate = growbox::climate;
  namespace io = growbox::app::climate_io;
  namespace output = growbox::app::output;
  ProductNoSend fake;
  output::ConfiguredOutputEquipment::Bindings bindings{};
  bindings[0] = {ipo::Driver::Rf433BinarySocket, 1U, 1U, 1U, &fake};
  bindings[1] = {ipo::Driver::Rf433BinarySocket, 3U, 3U, 3U, &fake};
  output::ConfiguredOutputEquipment equipment(compiled.profile.inventory, bindings,
                                              minimal ? 1U : 2U);
  assert(equipment.valid());
  output::ConfiguredOutputEquipment unavailable(compiled.profile.inventory, bindings, 0U);
  assert(unavailable.status() == output::EquipmentStatus::MissingAdapter);
  ipo::InputReadingRegistry readings(compiled.profile.inventory);
  assert(readings.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Temperature, 31.0, 0U, true));
  if (!minimal)
    assert(readings.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Humidity, 75.0, 0U, true));
  io::ClimateInputSnapshot frame{};
  profile::NeutralInputEvidence evidence{};
  assert(profile::projectNeutralInput(compiled, readings, 12U, equipment.capabilities(), frame,
                                      evidence));
  assert(frame.capabilities.exhaust_fan && !frame.capabilities.cooler);
  assert(evidence.outside_temperature.status == ipo::SignalSelectionStatus::MissingRole);
  climate::ClimateControllerInput input{};
  input.state.measurements = frame.measurements;
  input.targets = frame.targets;
  input.schedule = frame.schedule;
  input.capabilities = frame.capabilities;
  input.humidity_control_mode = frame.humidity_control_mode;
  input.sensor_timeout_ms = frame.sensor_timeout_ms;
  climate::ClimatePolicyEvaluation evaluation{};
  climate::policy::evaluate(climate::policy::ruleRequest(input), input, evaluation);
  const auto goals = climate::policy::diagnoseGoals(input, evaluation);
  assert(goals.unmet & climate::GoalTemperature);
  assert(goals.no_usable_route & climate::GoalTemperature);
  assert(goals.ventilation_uncertain & climate::GoalTemperature);
  assert((goals.disabled & climate::GoalHumidity) == (minimal ? climate::GoalHumidity : 0U));
  assert(evaluation.safe.co2_doser == 0.0F);
  if (minimal)
    assert(evaluation.safe.exhaust_fan == 0.0F);
  // Missing installed adapter never turns a structural route into capability.
  assert(profile::projectNeutralInput(compiled, readings, 12U, unavailable.capabilities(), frame,
                                      evidence));
  input.capabilities = frame.capabilities;
  climate::policy::evaluate(climate::policy::ruleRequest(input), input, evaluation);
  assert(climate::policy::diagnoseGoals(input, evaluation).no_equipment & climate::GoalTemperature);
}

// Host-only fault injection at the current inventory gate.
struct ProductHostGate final : profile::IpoActivationSafetyGate {
  profile::DurableIpoProfile active{}, previous{};
  unsigned calls{}, fail_at{};
  bool begun{};
  bool neutralRamSupported() const noexcept override {
    return true;
  }
  bool begin(const profile::DurableIpoProfile& candidate) noexcept override {
    previous = active;
    calls = 0U;
    begun = candidate.kind == profile::IpoStoredProfileKind::NeutralDraft;
    return begun;
  }
  bool stillSafe() noexcept override {
    return begun && ++calls != fail_at;
  }
  bool applyNeutral(const profile::DurableIpoProfile& candidate) noexcept override {
    if (!begun)
      return false;
    active = candidate;
    return true;
  }
  bool matchesNeutral(const profile::DurableIpoProfile& candidate) const noexcept override {
    profile::EncodedIpoProfile a{}, b{};
    return profile::encodeIpoProfile(active, a) == profile::IpoProfileCodecStatus::Ok &&
           profile::encodeIpoProfile(candidate, b) == profile::IpoProfileCodecStatus::Ok &&
           a.size == b.size && a.bytes == b.bytes;
  }
  bool restoreNeutral() noexcept override {
    active = previous;
    return true;
  }
  bool quiesced() const noexcept override {
    return !begun;
  }
  bool sealStoredIdentity(const profile::DurableIpoProfile&) noexcept override {
    return true;
  }
  bool storedIdentityMatches(const profile::DurableIpoProfile&) const noexcept override {
    return true;
  }
  void emergencyLock() noexcept override {
    assert(false && "unexpected quarantine");
  }
  void end() noexcept override {
    begun = false;
  }
};

// Distinct submitted configurations retain distinct canonical fingerprints.
// A malformed submission must not replay the previously validated candidate.
void testDistinctConfigurationFingerprints(const std::string& full) {
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  ProductHostGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate, false);
  assert(txn.applyAndSave(full.data(), full.size(), 0U) ==
         profile::IpoActivationResult::SavedVerified);
  const auto first = txn.readback().active_neutral_fingerprint;
  assert(txn.applyAndSave("not json", 8U, 1U) == profile::IpoActivationResult::InvalidCandidate);
  assert(txn.readback().active_neutral_fingerprint == first && ram.generation() == 1U);
  auto changed = full;
  const auto pos = changed.find("24.5");
  assert(pos != std::string::npos);
  changed.replace(pos, 4U, "26.0");
  assert(txn.applyAndSave(changed.data(), changed.size(), 1U) ==
         profile::IpoActivationResult::SavedVerified);
  assert(txn.readback().active_neutral_fingerprint != first);
  assert(ram.active().day.temperature_c == 26.0F);
  assert(journal.load().profile.generation == 2U);
  assert(journal.load().profile.kind == profile::IpoStoredProfileKind::NeutralDraft);
  assert(txn.readback().stored_record_valid);
}

void testLocalConfigurationApi(const std::string& full) {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Operation = admin::IpoAdminOperation;
  using Status = admin::IpoAdminStatus;
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  seedUnsupportedVersion();
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  admin::LocalRequestWindow live{100U, 17U};
  const auto read = [](const void* ctx) noexcept {
    return *static_cast<const admin::LocalRequestWindow*>(ctx);
  };
  // Exercise the current neutral API using the real parser and NVS journal.
  // The gate is a host-only fault seam; no output owner or hardware is touched.
  struct CurrentGate final : profile::IpoActivationSafetyGate {
    admin::LocalRequestWindow& live;
    bool allow{}, revoke{}, applied{}, restored{};
    explicit CurrentGate(admin::LocalRequestWindow& window) : live(window) {}
    bool neutralRamSupported() const noexcept override {
      return true;
    }
    bool begin(const profile::DurableIpoProfile& candidate) noexcept override {
      return allow && candidate.kind == profile::IpoStoredProfileKind::NeutralDraft;
    }
    bool stillSafe() noexcept override {
      return true;
    }
    bool applyNeutral(const profile::DurableIpoProfile&) noexcept override {
      applied = true;
      if (revoke)
        live.service = 0U;
      return true;
    }
    bool restoreNeutral() noexcept override {
      applied = false;
      restored = true;
      return true;
    }
    void emergencyLock() noexcept override {
      assert(false);
    }
    void end() noexcept override {}
  } gate(live);
  profile::IpoProfileActivationTransaction transaction(journal, ram, stored, gate, false);
  admin::IpoAdminApi api(transaction, read, &live);
  admin::IpoAdminRequest req{Operation::ActivateAndSave, full, 1U, 17U, 500U};
  const auto legacy_bytes = persistent;
  const auto legacy_commits = commit_counter;
  profile::EncodedIpoProfile saved{};
  assert(!api.handle({Operation::ReadSaved, {}, 0U, 17U, 500U}, &saved).operation_accepted);
  const auto rejected = api.handle(req);
  assert(rejected.status == Status::Handled && rejected.result == Result::StorageFailed &&
         !rejected.operation_accepted);
  assert(api.handle({Operation::ActivateAndSave, full, 1U, 17U, 500U}).result ==
         Result::StorageFailed);
  assert(persistent == legacy_bytes && commit_counter == legacy_commits && ram.generation() == 0U);

  // Start with a current-format saved configuration, not a migrated record.
  reset();
  profile::NeutralClimateProfile draft{};
  draft.temperature_enabled = true;
  assert(journal.commitNeutralDraft(draft, 0U) == profile::IpoJournalStatus::Ok);
  stored = journal.load();
  const auto original = persistent;
  const auto commits = commit_counter;
  const auto original_hash = runtime::runtimeScheduleFingerprint(ram.active());
  const auto original_crc = stored.stored_record_fingerprint;
  assert(api.handle({Operation::ReadSaved, {}, 0U, 17U, 500U}, &saved).operation_accepted);
  assert(saved.size > 0U && saved.bytes[4] == 3U);
  live.service = 0U;
  assert(api.handle(req).status == Status::Denied);
  live.service = 17U;
  auto activate = req;
  const auto denied = api.handle(activate);
  assert(denied.status == Status::Handled && denied.result == Result::QualificationMissing);
  assert(!denied.readback.active_is_builtin_mint && !denied.readback.active_is_neutral_ram);
  assert(denied.readback.stored_is_neutral_draft && denied.readback.stored_generation == 1U);
  live.service = 18U;
  assert(api.handle(activate).status == Status::Denied);
  activate.service = 18U;
  live.now_ms = 500U;
  assert(api.handle(activate).status == Status::Denied);
  live.now_ms = 401U;
  live.service = req.service = activate.service = 19U;
  req.deadline_ms = activate.deadline_ms = 500U;
  std::string too_large(profile::kMaximumIpoProfileJsonBytes + 1U, 'x');
  activate.body = too_large;
  assert(api.handle(activate).status == Status::InvalidRequest);
  activate.body = full;
  activate.base_generation = 0U;
  assert(api.handle(activate).result == Result::GenerationConflict);
  activate.base_generation = 1U;
  auto status = admin::IpoAdminRequest{Operation::Status, {}, 0U, 19U, 500U};
  assert(api.handle(status).readback.stored_generation == 1U);
  assert(persistent == original && commit_counter == commits && ram.generation() == 0U);

  // The listener disappears after neutral RAM apply but before durable save.
  // Restore actual current runtime state, never a historical firmware image.
  gate.allow = gate.revoke = true;
  assert(api.handle(activate).status == Status::Denied);
  assert(gate.restored && !gate.applied);
  assert(transaction.lastResult() == Result::RolledBack);
  assert(transaction.lastFailure() == Result::SafetyChanged);
  live.service = 20U;
  status.service = 20U;
  const auto after_revocation = api.handle(status);
  assert(after_revocation.status == Status::Handled);
  assert(after_revocation.result == Result::RolledBack);
  assert(after_revocation.failure == Result::SafetyChanged);
  assert(after_revocation.readback.stored_is_neutral_draft);
  assert(journal.load().profile.generation == 1U);
  assert(journal.load().stored_record_fingerprint == original_crc);
  assert(!transaction.readback().active_is_neutral_ram);
  assert(!transaction.readback().active_is_builtin_mint);
  assert(ram.generation() == 0U &&
         runtime::runtimeScheduleFingerprint(ram.active()) == original_hash);
  assert(persistent == original && commit_counter == commits);
  std::cout << "IPO_LOCAL_CONFIGURATION_CURRENT_CONTRACT_PASS\n";
}

// Exercise the actual two-slot journal and the public single-save API together.
// NVS is simulated; the production journal, decoder and transaction are real.
void testAtomicConfigurationJournal(const std::string& full) {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  ProductHostGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate, false);
  admin::LocalRequestWindow live{100U, 17U};
  const auto read = [](const void* ctx) noexcept {
    return *static_cast<const admin::LocalRequestWindow*>(ctx);
  };
  admin::IpoAdminApi api(txn, read, &live);
  admin::IpoAdminRequest req{admin::IpoAdminOperation::ActivateAndSave, full, 0U, 17U, 500U};
  const auto initial = api.handle(req);
  assert(initial.operation_accepted && initial.result == Result::SavedVerified);
  assert(initial.readback.active_is_neutral_ram && initial.readback.stored_generation == 1U);
  const auto initial_hash = runtime::runtimeScheduleFingerprint(ram.active());
  auto changed = full;
  const auto pos = changed.find("24.5");
  assert(pos != std::string::npos);
  changed.replace(pos, 4U, "26.0");
  req.body = changed;
  req.base_generation = 1U;
  for (const bool after_persist : {false, true}) {
    failCommit(2U, after_persist);
    const auto rejected = api.handle(req);
    assert(!rejected.operation_accepted && rejected.result == Result::RolledBack);
    assert(rejected.failure == Result::StorageFailed && !gate.begun);
    assert(rejected.readback.active_is_neutral_ram);
    assert(rejected.readback.active_neutral_fingerprint ==
           initial.readback.active_neutral_fingerprint);
    assert(journal.load().stored_record_fingerprint == initial.readback.stored_record_fingerprint);
    assert(runtime::runtimeScheduleFingerprint(ram.active()) == initial_hash);
  }
  failCommit(0U, false);
  const auto saved = api.handle(req);
  assert(saved.operation_accepted && saved.result == Result::SavedVerified);
  assert(saved.readback.stored_generation == 2U && ram.active().day.temperature_c == 26.0F);
  req.base_generation = 2U;
  const auto commits = commit_counter;
  assert(api.handle(req).result == Result::SavedVerified && commit_counter == commits);
  reboot();
  runtime::RuntimeScheduleProfileOwner cold;
  auto cold_store = journal.load();
  ProductHostGate cold_gate;
  profile::IpoProfileActivationTransaction restored(journal, cold, cold_store, cold_gate, false);
  assert(restored.armStoredBootRestore(100U) && restored.serviceStoredBootRestore(100U));
  assert(restored.readback().active_is_neutral_ram && cold.active().day.temperature_c == 26.0F);
  assert(restored.readback().stored_generation == 2U && commit_counter == 0U);
}

void testProductIntegration(const char* fixture_path) {
  using growbox::ipo::OutputRole;
  using Result = profile::IpoActivationResult;
  std::ifstream input(fixture_path);
  assert(input);
  const std::string full((std::istreambuf_iterator<char>(input)), {});
  testDistinctConfigurationFingerprints(full);
  testAtomicConfigurationJournal(full);
  testLocalConfigurationApi(full);
  reset();
  profile::IpoProfileNvsJournal journal;
  profile::NeutralClimateProfile initial{};
  assert(journal.commitNeutralDraft(initial, 0U) == profile::IpoJournalStatus::Ok);
  const auto original_store = persistent;
  const auto original_commits = commit_counter;
  runtime::RuntimeScheduleProfileOwner ram;
  const auto original_ram_hash = runtime::runtimeScheduleFingerprint(ram.active());
  auto observed = journal.load();
  const auto original_crc = observed.stored_record_fingerprint;
  profile::ClosedIpoActivationGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate, false);
  profile::NeutralCompilation compiled{};
  const auto unchanged = [&] {
    assert(persistent == original_store && commit_counter == original_commits);
    assert(ram.generation() == 0U &&
           runtime::runtimeScheduleFingerprint(ram.active()) == original_ram_hash);
    const auto truth = txn.readback();
    assert(!truth.active_is_builtin_mint && !truth.active_is_neutral_ram);
    assert(truth.stored_generation == 1U && truth.stored_record_fingerprint == original_crc);
  };
  const auto apply = [&](const std::string& json) {
    return txn.applyAndSave(json.data(), json.size(), 1U, nullptr, nullptr, &compiled);
  };
  assert(apply(full) == Result::QualificationMissing && compiled.valid());
  assert(compiled.output_plan.find(OutputRole::Exhaust));
  assert(compiled.output_plan.find(OutputRole::Humidifier));
  assert(compiled.output_plan.find(OutputRole::Light));
  unchanged();

  for (const bool minimal : {true, false}) {
    assert(apply(productSubset(full, minimal)) == Result::QualificationMissing && compiled.valid());
    testGoalEvidence(compiled, minimal);
    assert(compiled.profile.temperature_enabled);
    assert(compiled.profile.humidity_enabled == !minimal);
    assert(compiled.output_plan.find(OutputRole::Exhaust));
    assert(!compiled.output_plan.find(OutputRole::Light));
    assert((compiled.output_plan.find(OutputRole::Humidifier) != nullptr) == !minimal);
    unchanged();
  }
  assert(apply("not json") == Result::InvalidCandidate && !compiled.valid());
  unchanged();

  // Current configuration is committed atomically.
  ProductHostGate host;
  profile::IpoProfileActivationTransaction qualified(journal, ram, observed, host, false);
  auto changed = full;
  const auto pos = changed.find("24.5");
  assert(pos != std::string::npos);
  changed.replace(pos, 4U, "26.0");
  host.fail_at = 3U;
  assert(qualified.applyAndSave(changed.data(), changed.size(), 1U, nullptr, nullptr, &compiled) ==
         Result::RolledBack);
  assert(compiled.valid());
  assert(qualified.lastFailure() == Result::SafetyChanged);
  assert(journal.load().stored_record_fingerprint == original_crc);
  assert(runtime::runtimeScheduleFingerprint(ram.active()) == original_ram_hash);
  assert(!qualified.readback().active_is_neutral_ram);
  assert(persistent == original_store && commit_counter == original_commits);
  host.fail_at = 0U;
  failCommit(2U, true);
  assert(qualified.applyAndSave(changed.data(), changed.size(), 1U) == Result::RolledBack);
  assert(journal.load().stored_record_fingerprint == original_crc);
  assert(!qualified.readback().active_is_neutral_ram);
  assert(runtime::runtimeScheduleFingerprint(ram.active()) == original_ram_hash);
  failCommit(0U, false);
  assert(qualified.applyAndSave(changed.data(), changed.size(), 1U) == Result::SavedVerified);
  assert(qualified.readback().active_is_neutral_ram &&
         qualified.readback().stored_generation == 2U);
  assert(ram.active().day.temperature_c == 26.0F);
  assert(journal.load().profile.kind == profile::IpoStoredProfileKind::NeutralDraft);
  assert(journal.load().profile.generation == 2U);
  reboot();
  runtime::RuntimeScheduleProfileOwner cold;
  auto stored = journal.load();
  ProductHostGate cold_gate;
  profile::IpoProfileActivationTransaction cold_txn(journal, cold, stored, cold_gate, false);
  assert(cold_txn.readback().stored_generation == 2U);
  assert(!cold_txn.readback().active_is_neutral_ram && cold.generation() == 0U);
  assert(cold_txn.armStoredBootRestore(100U));
  assert(cold_txn.serviceStoredBootRestore(100U));
  assert(cold_txn.readback().active_is_neutral_ram && cold.active().day.temperature_c == 26.0F);
  assert(journal.load().profile.generation == 2U && commit_counter == 0U);
  std::cout << "P1_CURRENT_GOAL_EVIDENCE_AND_REAL_JOURNAL_PASS\n";
}
} // namespace
