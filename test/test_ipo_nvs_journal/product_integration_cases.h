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

// Explicit host-only fault injection at the existing gate seam.
struct ProductHostGate final : profile::IpoActivationSafetyGate {
  unsigned calls{0U};
  unsigned fail_at{0U};
  bool begin(const profile::DurableIpoProfile&) noexcept override {
    calls = 0U;
    return true;
  }
  bool stillSafe() noexcept override {
    return ++calls != fail_at;
  }
  void emergencyLock() noexcept override {
    assert(false && "unexpected quarantine");
  }
  void end() noexcept override {}
};

// Same stored base, different validated draft. A stale preview must never
// authorize the replacement draft. Use real parser and fake NVS only.
void testDistinctPreviewFingerprints(const std::string& full) {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  const auto saved = persistent;
  const auto writes = commit_counter;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  ProductHostGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  const auto first = txn.preview(full.data(), full.size());
  auto changed = full;
  const auto pos = changed.find("24.5");
  assert(pos != std::string::npos);
  changed.replace(pos, 4U, "26.0");
  const auto second = txn.preview(changed.data(), changed.size());
  assert(first.valid_candidate && second.valid_candidate);
  assert(first.base_generation == second.base_generation);
  assert(first.candidate_generation == second.candidate_generation);
  assert(first.candidate_crc32 != second.candidate_crc32);
  assert(txn.activate(first.base_generation, first.candidate_crc32) ==
         profile::IpoActivationResult::TokenConflict);
  assert(persistent == saved && commit_counter == writes && ram.generation() == 0U);
  assert(txn.activate(second.base_generation, second.candidate_crc32) ==
         profile::IpoActivationResult::AppliedVerified);
  assert(txn.readback().stored_record_fingerprint == second.candidate_crc32);
  assert(ram.active().day.temperature_c == 26.0F);
}

// The existing RAM owner applies schedule settings only. A durable graph
// that changes actual equipment or input bindings cannot become active truth.
void testScheduleOnlyOwnerRejectsUnappliedBindings(const std::string& full) {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  const auto saved = persistent;
  const auto writes = commit_counter;
  runtime::RuntimeScheduleProfileOwner ram;
  auto stored = journal.load();
  ProductHostGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, stored, gate);
  auto changed = full;
  const auto dwell = changed.find("120000");
  assert(dwell != std::string::npos);
  changed.replace(dwell, 6U, "240000");
  const auto p = txn.preview(changed.data(), changed.size());
  assert(p.valid_candidate && p.neutral_compiled && !p.fixed_runtime_bindings_match);
  assert(txn.activate(p.base_generation, p.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(persistent == saved && commit_counter == writes && ram.generation() == 0U);
  assert(!txn.readback().active_is_operator_v2);
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_Parse(full.c_str()), cJSON_Delete);
  assert(json);
  auto* signals = cJSON_GetObjectItemCaseSensitive(json.get(), "signals");
  assert(signals && cJSON_GetArraySize(signals) == 6);
  cJSON_DeleteItemFromArray(signals, 4);
  cJSON_DeleteItemFromArray(signals, 3);
  char* raw = cJSON_PrintUnformatted(json.get());
  assert(raw);
  const std::string subset(raw);
  cJSON_free(raw);
  const auto q = txn.preview(subset.data(), subset.size());
  assert(q.valid_candidate && q.neutral_compiled && !q.fixed_runtime_bindings_match);
  assert(txn.activate(q.base_generation, q.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  assert(persistent == saved && commit_counter == writes && ram.generation() == 0U);
  const auto good = txn.preview(full.data(), full.size());
  assert(good.valid_candidate && good.fixed_runtime_bindings_match);
  assert(txn.activate(good.base_generation, good.candidate_crc32) ==
         profile::IpoActivationResult::AppliedVerified);
  assert(txn.readback().active_is_operator_v2);
}

void testLocalConfigurationApi(const std::string& full) {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Operation = admin::IpoAdminOperation;
  using Status = admin::IpoAdminStatus;
  using Result = profile::IpoActivationResult;
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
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
  admin::IpoAdminRequest req{Operation::Preview, full, 1U, 0U, 17U, 500U};
  const auto legacy_bytes = persistent;
  const auto legacy_commits = commit_counter;
  profile::EncodedIpoProfile saved{};
  assert(!api.handle({Operation::ReadSaved, {}, 0U, 0U, 17U, 500U}, &saved).operation_accepted);
  const auto rejected = api.handle(req);
  assert(rejected.status == Status::Handled && rejected.result == Result::StorageFailed &&
         !rejected.preview.valid_candidate);
  assert(api.handle({Operation::ActivateAndSave, {}, 1U, 0U, 17U, 500U}).result ==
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
  assert(api.handle({Operation::ReadSaved, {}, 0U, 0U, 17U, 500U}, &saved).operation_accepted);
  assert(saved.size > 0U && saved.bytes[4] == 3U);
  live.service = 0U;
  assert(api.handle(req).status == Status::Denied);
  live.service = 17U;
  auto preview = api.handle(req);
  assert(preview.status == Status::Handled && preview.preview.valid_candidate);
  assert(!preview.readback.active_is_builtin_mint && !preview.readback.active_is_operator_v2);
  assert(preview.readback.stored_is_neutral_draft && preview.readback.stored_generation == 1U);
  const auto token = preview.preview;
  auto activate = admin::IpoAdminRequest{Operation::ActivateAndSave, {},  token.base_generation,
                                         token.candidate_crc32,      17U, 500U};
  auto denied = api.handle(activate);
  assert(denied.status == Status::Handled && denied.result == Result::QualificationMissing);
  assert(api.handle(activate).status == Status::PreviewRequired);
  assert(api.handle(req).preview.valid_candidate);
  live.service = 18U;
  assert(api.handle(activate).status == Status::Denied);
  activate.service = 18U;
  assert(api.handle(activate).status == Status::PreviewRequired);
  req.service = 18U;
  assert(api.handle(req).preview.valid_candidate);
  live.now_ms = 500U;
  assert(api.handle(activate).status == Status::Denied);
  live.now_ms = 401U;
  live.service = req.service = activate.service = 19U;
  req.deadline_ms = activate.deadline_ms = 500U;
  assert(api.handle(activate).status == Status::PreviewRequired);
  std::string too_large(profile::kMaximumIpoProfileJsonBytes + 1U, 'x');
  req.body = too_large;
  assert(api.handle(req).status == Status::InvalidRequest);
  req.body = full;
  assert(api.handle(activate).status == Status::PreviewRequired);
  auto status = admin::IpoAdminRequest{Operation::Status, {}, 0U, 0U, 19U, 500U};
  assert(api.handle(status).readback.stored_generation == 1U);
  assert(persistent == original && commit_counter == commits && ram.generation() == 0U);

  // The listener disappears after neutral RAM apply but before durable save.
  // Restore actual current runtime state, never a historical firmware image.
  gate.allow = gate.revoke = true;
  preview = api.handle(req);
  assert(preview.preview.valid_candidate);
  activate.base_generation = preview.preview.base_generation;
  activate.candidate_crc32 = preview.preview.candidate_crc32;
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

void testProductIntegration(const char* fixture_path) {
  using growbox::ipo::OutputRole;
  std::ifstream input(fixture_path);
  assert(input);
  const std::string full((std::istreambuf_iterator<char>(input)), {});
  testDistinctPreviewFingerprints(full);
  testScheduleOnlyOwnerRejectsUnappliedBindings(full);
  testLocalConfigurationApi(full);
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  const auto original_store = persistent;
  const auto original_commit_count = commit_counter;
  runtime::RuntimeScheduleProfileOwner ram;
  const auto original_ram_hash = runtime::runtimeScheduleFingerprint(ram.active());
  auto observed = journal.load();
  const auto original_crc = observed.stored_record_fingerprint;
  profile::ClosedIpoActivationGate gate;
  profile::IpoProfileActivationTransaction txn(journal, ram, observed, gate);
  profile::NeutralCompilation compiled{};
  const auto unchanged = [&] {
    assert(persistent == original_store && commit_counter == original_commit_count);
    assert(ram.generation() == 0U &&
           runtime::runtimeScheduleFingerprint(ram.active()) == original_ram_hash);
    const auto truth = txn.readback();
    assert(truth.active_is_builtin_mint && !truth.active_is_operator_v2);
    assert(truth.stored_generation == 1U && truth.stored_record_fingerprint == original_crc);
  };
  const auto prepare = [&](const std::string& json) {
    return txn.preview(json.data(), json.size(), &compiled);
  };
  auto preview = prepare(full);
  assert(preview.neutral_compiled && compiled.valid() && preview.valid_candidate);
  assert(preview.status == profile::IpoStagingStatus::Prepared);
  assert(preview.base_generation == 1U && preview.candidate_generation == 2U);
  assert(compiled.profile.source_generation == 2U);
  assert(compiled.output_plan.find(OutputRole::Exhaust));
  assert(compiled.output_plan.find(OutputRole::Humidifier));
  assert(compiled.output_plan.find(OutputRole::Light));
  unchanged();
  assert(txn.activate(preview.base_generation, preview.candidate_crc32) ==
         profile::IpoActivationResult::QualificationMissing);
  unchanged();

  for (const bool minimal : {true, false}) {
    const auto subset = productSubset(full, minimal);
    preview = prepare(subset);
    assert(preview.neutral_compiled && compiled.valid() && !preview.valid_candidate);
    assert(preview.status == profile::IpoStagingStatus::UnsupportedHardware);
    assert(preview.board_status ==
           (minimal ? growbox::ipo::CrowPanelAdmissionStatus::MissingRequiredInput
                    : growbox::ipo::CrowPanelAdmissionStatus::MissingRequiredOutput));
    testGoalEvidence(compiled, minimal);
    assert(compiled.profile.temperature_enabled);
    assert(compiled.profile.humidity_enabled == !minimal);
    assert(compiled.output_plan.find(OutputRole::Exhaust));
    assert(!compiled.output_plan.find(OutputRole::Light));
    assert((compiled.output_plan.find(OutputRole::Humidifier) != nullptr) == !minimal);
    assert(txn.activate(preview.base_generation, preview.candidate_crc32) ==
           profile::IpoActivationResult::NotPrepared);
    unchanged();
  }
  const auto prior = prepare(full);
  assert(prior.valid_candidate);
  preview = prepare("not json");
  assert(!preview.neutral_compiled && !compiled.valid() && !preview.valid_candidate);
  assert(txn.activate(prior.base_generation, prior.candidate_crc32) ==
         profile::IpoActivationResult::NotPrepared);
  unchanged();
  std::cout << "P1_REAL_PARSER_JOURNAL_CLOSED_GATE_PASS\n";

  // Verify stored/active/rollback with the real journal on the NVS API double.
  // This gate exists only inside this host fixture; production stays closed.
  ProductHostGate host;
  profile::IpoProfileActivationTransaction qualified(journal, ram, observed, host);
  auto changed = full;
  const auto pos = changed.find("24.5");
  assert(pos != std::string::npos);
  changed.replace(pos, 4U, "26.0");
  preview = qualified.preview(changed.data(), changed.size(), &compiled);
  assert(preview.valid_candidate && compiled.valid());
  host.fail_at = 3U;
  assert(qualified.activate(preview.base_generation, preview.candidate_crc32) ==
         profile::IpoActivationResult::RolledBack);
  assert(qualified.lastFailure() == profile::IpoActivationResult::SafetyChanged);
  assert(journal.load().profile.generation == 1U);
  assert(qualified.readback().stored_record_fingerprint == original_crc);
  assert(runtime::runtimeScheduleFingerprint(ram.active()) == original_ram_hash);
  assert(!qualified.readback().active_is_operator_v2);
  host.fail_at = 0U;
  preview = qualified.preview(changed.data(), changed.size(), &compiled);
  assert(preview.valid_candidate);
  assert(qualified.activate(preview.base_generation, preview.candidate_crc32) ==
         profile::IpoActivationResult::AppliedVerified);
  assert(qualified.readback().active_is_operator_v2 &&
         qualified.readback().stored_generation == 2U);
  assert(ram.active().day.temperature_c == 26.0F);
  reboot();
  runtime::RuntimeScheduleProfileOwner cold;
  auto stored = journal.load();
  profile::IpoProfileActivationTransaction cold_txn(journal, cold, stored, gate);
  assert(cold_txn.readback().stored_generation == 2U);
  assert(cold_txn.readback().active_is_builtin_mint && !cold_txn.readback().active_is_operator_v2);
  std::cout << "P1_GOAL_EVIDENCE_AND_REAL_JOURNAL_ROLLBACK_PASS\n";
}
} // namespace
