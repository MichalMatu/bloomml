#include "IpoBoardAdmission.h"
#include "climate/runtime/network/LocalWifiNvsStore.h"
#include "climate/runtime/network/LocalWifiPersistenceDecision.h"
#include "climate/runtime/profile/IpoProfileNvsJournal.h"
#include "climate/runtime/profile/IpoProfileReadback.h"
#include "climate/runtime/profile/ShellyIdentityStore.h"
#include "climate/runtime/schedule/RuntimeScheduleProfile.h"
#include "nvs.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {
using Bytes = std::vector<std::uint8_t>;
using Keyspace = std::map<std::string, Bytes>;
using Partition = std::map<std::string, Keyspace>;
struct Handle {
  std::string ns;
  Keyspace staged;
  bool writable{false};
};
Partition persistent;
std::map<nvs_handle_t, Handle> handles;
nvs_handle_t next_handle{1};
unsigned commit_counter{0};
unsigned fail_commit_number{0};
bool fail_after_persist{false};
unsigned wifi_reads{0};
unsigned fail_wifi_read_from{0};
unsigned fail_wifi_read_count{0};

void reset() {
  persistent.clear();
  handles.clear();
  next_handle = 1;
  commit_counter = 0;
  fail_commit_number = 0;
  fail_after_persist = false;
  wifi_reads = 0;
  fail_wifi_read_from = 0;
  fail_wifi_read_count = 0;
}
void reboot() {
  // Forget volatile NVS handles and uncommitted mutations. Only successfully
  // persisted pages survive the simulated power cut.
  handles.clear();
  commit_counter = 0;
}
void failCommit(unsigned ordinal, bool after_persist) {
  commit_counter = 0;
  fail_commit_number = ordinal;
  fail_after_persist = after_persist;
}
void persist(const Handle& h) {
  if (h.staged.empty())
    persistent.erase(h.ns);
  else
    persistent[h.ns] = h.staged;
}
bool hasKey(const char* ns, const char* key) {
  const auto it = persistent.find(ns);
  return it != persistent.end() && it->second.count(key) != 0;
}
void corrupt(const char* ns, const char* key) {
  auto& bytes = persistent.at(ns).at(key);
  assert(bytes.size() > 12U);
  bytes[12] ^= 0x40U; // corrupt contents without fixing CRC
}
} // namespace

esp_err_t nvs_open(const char* ns, int mode, nvs_handle_t* handle) {
  if (ns == nullptr || handle == nullptr)
    return ESP_FAIL;
  if (mode == NVS_READONLY && persistent.count(ns) == 0U)
    return ESP_ERR_NVS_NOT_FOUND;
  const auto id = next_handle++;
  handles[id] =
      Handle{ns, persistent.count(ns) ? persistent.at(ns) : Keyspace{}, mode == NVS_READWRITE};
  *handle = id;
  return ESP_OK;
}
void nvs_close(nvs_handle_t handle) {
  handles.erase(handle);
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* value, std::size_t* length) {
  const auto it = handles.find(handle);
  if (it == handles.end() || key == nullptr || length == nullptr)
    return ESP_FAIL;
  if (it->second.ns == "gb_wifi") {
    ++wifi_reads;
    if (fail_wifi_read_count != 0U && wifi_reads >= fail_wifi_read_from) {
      --fail_wifi_read_count;
      return ESP_FAIL;
    }
  }
  const auto data = it->second.staged.find(key);
  if (data == it->second.staged.end())
    return ESP_ERR_NVS_NOT_FOUND;
  if (value == nullptr) {
    *length = data->second.size();
    return ESP_OK;
  }
  if (*length < data->second.size())
    return ESP_ERR_NVS_INVALID_LENGTH;
  std::memcpy(value, data->second.data(), data->second.size());
  *length = data->second.size();
  return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* value,
                       std::size_t length) {
  const auto it = handles.find(handle);
  if (it == handles.end() || !it->second.writable || key == nullptr || value == nullptr ||
      length == 0U)
    return ESP_FAIL;
  const auto* bytes = static_cast<const std::uint8_t*>(value);
  it->second.staged[key] = Bytes(bytes, bytes + length);
  return ESP_OK;
}
esp_err_t nvs_get_u8(nvs_handle_t handle, const char* key, std::uint8_t* value) {
  if (value == nullptr)
    return ESP_FAIL;
  std::size_t length = sizeof(*value);
  const auto status = nvs_get_blob(handle, key, value, &length);
  return status == ESP_OK && length != 1U ? ESP_FAIL : status;
}
esp_err_t nvs_set_u8(nvs_handle_t handle, const char* key, std::uint8_t value) {
  return nvs_set_blob(handle, key, &value, sizeof(value));
}
esp_err_t nvs_erase_all(nvs_handle_t handle) {
  const auto it = handles.find(handle);
  if (it == handles.end() || !it->second.writable)
    return ESP_FAIL;
  it->second.staged.clear();
  return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle) {
  const auto it = handles.find(handle);
  if (it == handles.end() || !it->second.writable)
    return ESP_FAIL;
  ++commit_counter;
  const bool fail = fail_commit_number != 0U && commit_counter == fail_commit_number;
  if (!fail || fail_after_persist)
    persist(it->second);
  return fail ? ESP_FAIL : ESP_OK;
}

namespace {
namespace profile = growbox::app::climate_io::runtime::profile;
namespace runtime = growbox::app::climate_io::runtime;
profile::NeutralClimateProfile draftForGeneration(std::uint32_t generation) {
  profile::NeutralClimateProfile draft{};
  draft.source_generation = generation - 1U;
  draft.temperature_enabled = true;
  draft.schedule.day.temperature_c += static_cast<float>(generation);
  return draft;
}
profile::DurableIpoProfile candidate(std::uint32_t generation) {
  profile::DurableIpoProfile record{};
  assert(profile::makeNeutralDraftRecord(draftForGeneration(generation), generation, record));
  return record;
}
void seededGeneration1(profile::IpoProfileNvsJournal& journal) {
  assert(journal.commitNeutralDraft(draftForGeneration(1), 0U) == profile::IpoJournalStatus::Ok);
  assert(journal.load().profile.generation == 1U);
}

// Valid checksum but unsupported historical version; no codec for old layout.
void seedUnsupportedVersion() {
  profile::EncodedIpoProfile encoded{};
  assert(profile::encodeIpoProfile(candidate(1), encoded) == profile::IpoProfileCodecStatus::Ok);
  encoded.bytes[4] = 2U;
  const auto crc = profile::profileCrc32(encoded.bytes.data(), encoded.size - 4U);
  for (unsigned i = 0; i < 4U; ++i)
    encoded.bytes[encoded.size - 4U + i] = static_cast<std::uint8_t>(crc >> (8U * i));
  persistent["gb_ipoprof"]["slot_a"] =
      Bytes(encoded.bytes.begin(), encoded.bytes.begin() + encoded.size);
  persistent["gb_ipoprof"]["active"] = Bytes{0U};
}

void testStoreRebootAndIsolatedRollback() {
  reset();
  persistent["gb_outstate"]["keep"] = Bytes{42U, 77U};
  profile::IpoProfileNvsJournal journal;
  assert(journal.load().status == profile::IpoJournalStatus::NotFound);
  seededGeneration1(journal);
  const auto saved = journal.load();
  assert(saved.stored && saved.stored_fingerprint_valid && !saved.selected_backup);
  profile::EncodedIpoProfile encoded{};
  assert(profile::encodeIpoProfile(candidate(1), encoded) == profile::IpoProfileCodecStatus::Ok);
  assert(saved.stored_record_fingerprint == profile::profileRecordFingerprint(encoded));
  reboot();
  assert(journal.load().profile.generation == 1U);
  assert(journal.load().stored_record_fingerprint == saved.stored_record_fingerprint);
  assert(journal.rollbackTo(1U, 0U) == profile::IpoJournalStatus::Ok);
  reboot();
  assert(journal.load().status == profile::IpoJournalStatus::NotFound);
  assert(!hasKey("gb_ipoprof", "active"));
  assert(!hasKey("gb_ipoprof", "slot_a"));
  assert(!hasKey("gb_ipoprof", "slot_b"));
  assert(persistent.at("gb_outstate").at("keep") == (Bytes{42U, 77U}));
}
void testTwoPhaseBeforeFlipKeepsPrevious() {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  failCommit(2U, false); // second nvs_commit: selector not persisted
  assert(journal.commitNeutralDraft(draftForGeneration(2), 1U) ==
         profile::IpoJournalStatus::WriteFailed);
  reboot();
  const auto truth = journal.load();
  assert(truth.status == profile::IpoJournalStatus::Ok);
  assert(truth.profile.generation == 1U && !truth.selected_backup);
  assert(hasKey("gb_ipoprof", "slot_b"));
}
void testAfterFlipRequiresRollback() {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  failCommit(2U, true); // selector persisted; writer sees failure
  assert(journal.commitNeutralDraft(draftForGeneration(2), 1U) ==
         profile::IpoJournalStatus::WriteFailed);
  reboot();
  assert(journal.load().profile.generation == 2U);
  assert(journal.rollbackTo(2U, 1U) == profile::IpoJournalStatus::Ok);
  reboot();
  const auto truth = journal.load();
  assert(truth.status == profile::IpoJournalStatus::Ok);
  assert(truth.profile.generation == 1U && !truth.selected_backup);
}
void testInterruptedFirstEverWrite() {
  reset();
  profile::IpoProfileNvsJournal journal;
  failCommit(1U, false);
  assert(journal.commitNeutralDraft(draftForGeneration(1), 0U) ==
         profile::IpoJournalStatus::WriteFailed);
  reboot();
  assert(journal.load().status == profile::IpoJournalStatus::NotFound);

  reset();
  failCommit(1U, true); // orphaned data with no selector: fail-closed
  assert(journal.commitNeutralDraft(draftForGeneration(1), 0U) ==
         profile::IpoJournalStatus::WriteFailed);
  reboot();
  assert(journal.load().status == profile::IpoJournalStatus::Corrupt);
}
void testCorruptSelectionBackupAndBothSlots() {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  assert(journal.commitNeutralDraft(draftForGeneration(2), 1U) == profile::IpoJournalStatus::Ok);
  corrupt("gb_ipoprof", "slot_b");
  reboot();
  const auto backup = journal.load();
  assert(backup.status == profile::IpoJournalStatus::RecoveredFromBackup);
  assert(backup.selected_backup && backup.stored && backup.profile.generation == 1U);
  assert(journal.commitNeutralDraft(draftForGeneration(3), 2U) ==
         profile::IpoJournalStatus::Corrupt);
  corrupt("gb_ipoprof", "slot_a");
  assert(journal.load().status == profile::IpoJournalStatus::Corrupt);
}
void testNeutralDraftUsesExistingJournal() {
  using Kind = profile::IpoStoredProfileKind;
  using Status = profile::IpoJournalStatus;
  reset();
  persistent["gb_outstate"]["keep"] = Bytes{42U, 77U};
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  const auto previous = journal.load();
  profile::NeutralClimateProfile draft{};
  draft.source_generation = 1U;
  draft.temperature_enabled = true;
  draft.schedule.day.temperature_c = 27.0F;
  profile::DurableIpoProfile record{};
  assert(profile::makeNeutralDraftRecord(draft, 2U, record));
  const auto count = commit_counter;
  assert(journal.commitNeutralDraft(draft, 0U) == Status::GenerationConflict);
  assert(commit_counter == count);
  assert(journal.commitNeutralDraft(draft, 1U) == Status::Ok);
  reboot();
  auto stored = journal.load();
  assert(stored.status == Status::Ok && stored.profile.kind == Kind::NeutralDraft);
  assert(stored.profile.generation == 2U && stored.stored_fingerprint_valid);
  profile::NeutralClimateProfile restored{};
  assert(profile::restoreNeutralDraft(stored.profile, restored));
  assert(restored.temperature_enabled && restored.inventory.device_count == 0U);
  assert(restored.schedule.day.temperature_c == 27.0F);
  runtime::RuntimeScheduleProfileOwner ram;
  const auto truth = profile::buildIpoProfileReadback(ram, stored);
  assert(truth.stored_is_neutral_draft && truth.stored_record_valid &&
         truth.active_is_builtin_mint && !truth.active_is_neutral_ram);
  assert(ram.generation() == 0U);
  // A failed selector commit cannot promote a partially written draft.
  restored.schedule.day.temperature_c = 29.0F;
  failCommit(2U, false);
  assert(journal.commitNeutralDraft(restored, 2U) == Status::WriteFailed);
  reboot();
  assert(journal.load().stored_record_fingerprint == stored.stored_record_fingerprint);
  failCommit(0U, false);
  // Previous slot can be overwritten by the unsuccessful new successor.
  // Test current-format compensation with exactly one successor.
  reset();
  persistent["gb_outstate"]["keep"] = Bytes{42U, 77U};
  seededGeneration1(journal);
  assert(journal.commitNeutralDraft(draft, 1U) == Status::Ok);
  assert(journal.rollbackTo(2U, 1U) == Status::Ok);
  reboot();
  stored = journal.load();
  assert(stored.status == Status::Ok && stored.profile.kind == Kind::NeutralDraft);
  assert(stored.stored_record_fingerprint == previous.stored_record_fingerprint);
  assert(persistent.at("gb_outstate").at("keep") == (Bytes{42U, 77U}));
  reset();
  draft.source_generation = 0U;
  assert(journal.commitNeutralDraft(draft, 0U) == Status::Ok);
  assert(journal.rollbackTo(1U, 0U) == Status::Ok);
  assert(journal.load().status == Status::NotFound);
}

void testRejectUnsupportedVersion() {
  reset();
  seedUnsupportedVersion();
  profile::IpoProfileNvsJournal journal;
  const auto original = persistent;
  assert(journal.load().status == profile::IpoJournalStatus::Corrupt);
  assert(journal.commitNeutralDraft(draftForGeneration(1), 0U) ==
         profile::IpoJournalStatus::Corrupt);
  assert(persistent == original && commit_counter == 0U);
}

void testConflictAndRollbackGuards() {
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  assert(journal.commitNeutralDraft(draftForGeneration(2), 0U) ==
         profile::IpoJournalStatus::GenerationConflict);
  assert(journal.rollbackTo(1U, 1U) == profile::IpoJournalStatus::GenerationConflict);
  assert(journal.rollbackTo(7U, 0U) == profile::IpoJournalStatus::GenerationConflict);
  assert(journal.load().profile.generation == 1U);
}
} // namespace

static void testLocalWifiStore() {
  using namespace growbox::app::climate_io::runtime;
  reset();
  persistent["gb_outstate"]["keep"] = Bytes{42U};
  LocalWifiNvsStore store;
  LocalWifiProfile saved{};
  assert(store.loadProfile(saved) == LocalWifiStoreResult::Missing);
  assert(saved.mode == LocalWifiMode::Ap);
  RuntimeWifiConfig setup{};
  persistent["gb_wifi"]["setup_v1"] = Bytes(100U, 1U);
  assert(store.loadSetupAp(setup) == LocalWifiStoreResult::Missing);
  assert(persistent["gb_wifi"]["setup_v1"] == Bytes(100U, 1U));
  setup.ssid[0] = 'a';
  setup.ssid_length = 1U;
  setup.password.fill('x');
  setup.password_length = 7U;
  assert(store.saveSetupAp(setup) == LocalWifiStoreResult::Invalid);
  setup.password_length = 0U;
  assert(store.saveSetupAp(setup) == LocalWifiStoreResult::Ok);
  reboot();
  assert(store.loadSetupAp(setup) == LocalWifiStoreResult::Ok && setup.password_length == 0U);
  setup.password.fill('x');
  setup.password_length = 8U;
  assert(store.saveSetupAp(setup) == LocalWifiStoreResult::Ok);
  reboot();
  assert(store.loadSetupAp(setup) == LocalWifiStoreResult::Ok && setup.password_length == 8U);
  setup.password.fill('x');
  setup.password_length = 20U;
  assert(store.saveSetupAp(setup) == LocalWifiStoreResult::Ok);
  saved.mode = LocalWifiMode::Sta;
  saved.station = setup;
  assert(store.saveProfile(saved) == LocalWifiStoreResult::Ok);
  reboot();
  LocalWifiProfile loaded{};
  assert(store.loadProfile(loaded) == LocalWifiStoreResult::Ok);
  assert(loaded.mode == LocalWifiMode::Sta && loaded.station.password_length == 20U);
  assert(store.loadSetupAp(setup) == LocalWifiStoreResult::Ok);
  // A failed pre-persist commit leaves the previous profile intact.
  saved.mode = LocalWifiMode::ApSta;
  failCommit(1U, false);
  assert(store.saveProfile(saved) == LocalWifiStoreResult::Unavailable);
  reboot();
  assert(store.loadProfile(loaded) == LocalWifiStoreResult::Ok &&
         loaded.mode == LocalWifiMode::Sta);
  // A post-persist failure is resolved from readback rather than guessed.
  failCommit(1U, true);
  assert(store.saveProfile(saved) == LocalWifiStoreResult::Ok);
  reboot();
  assert(store.loadProfile(loaded) == LocalWifiStoreResult::Ok &&
         loaded.mode == LocalWifiMode::ApSta);
  // Invalid records clear output credentials and are not rewritten on read.
  persistent["gb_wifi"]["profile_v1"][0] = 9U;
  assert(store.loadProfile(loaded) == LocalWifiStoreResult::Invalid);
  assert(loaded.mode == LocalWifiMode::Ap && loaded.station.password_length == 0U);
  assert(persistent["gb_wifi"]["profile_v1"][0] == 9U);
  persistent["gb_wifi"]["setup_v2"][0] = 9U;
  assert(store.loadSetupAp(setup) == LocalWifiStoreResult::Invalid);
  assert(setup.password_length == 0U && setup.ssid_length == 0U);
  assert(persistent["gb_outstate"]["keep"] == Bytes{42U});
}

static void testInternetTimeStore() {
  using namespace growbox::app::climate_io::runtime;
  reset();
  LocalWifiNvsStore store;
  bool enabled = false;
  assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Missing && enabled);
  assert(!hasKey("gb_wifi", "time_v1"));
  persistent["gb_wifi"]["profile_v1"] = Bytes(100U, 7U);
  persistent["gb_wifi"]["setup_v2"] = Bytes(100U, 8U);
  assert(store.saveInternetTime(false) == LocalWifiStoreResult::Ok);
  reboot();
  assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Ok && !enabled);
  failCommit(1U, false);
  assert(store.saveInternetTime(true) == LocalWifiStoreResult::Unavailable);
  reboot();
  assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Ok && !enabled);
  failCommit(1U, true);
  assert(store.saveInternetTime(true) == LocalWifiStoreResult::Ok);
  reboot();
  assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Ok && enabled);
  persistent["gb_wifi"]["time_v1"][1] = 2U;
  assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Invalid && !enabled);
  assert(persistent["gb_wifi"]["profile_v1"] == Bytes(100U, 7U));
  assert(persistent["gb_wifi"]["setup_v2"] == Bytes(100U, 8U));
}

// Actual Wi-Fi adapter, only the host fake injects transient read errors.
// The shared fake's non-Wi-Fi namespace behavior is unchanged.
static void testWifiWriteVerification() {
  using namespace growbox::app::climate_io::runtime;
  for (unsigned kind = 0; kind < 3; ++kind) {
    for (unsigned scenario = 0; scenario < 9; ++scenario) {
      reset();
      persistent["gb_outstate"]["keep"] = Bytes{42U};
      LocalWifiNvsStore store;
      RuntimeWifiConfig setup{};
      setup.ssid[0] = 'a';
      setup.ssid_length = 1U;
      setup.password.fill('x');
      setup.password_length = 8U;
      LocalWifiProfile profile{};
      profile.mode = LocalWifiMode::Sta;
      profile.station = setup;
      assert(store.saveProfile(profile) == LocalWifiStoreResult::Ok);
      assert(store.saveSetupAp(setup) == LocalWifiStoreResult::Ok);
      assert(store.saveInternetTime(false) == LocalWifiStoreResult::Ok);
      const auto baseline = persistent;
      wifi_reads = 0;
      // 0: prior read fails (no write); 1: known old; 2: known new despite
      // commit error; 3/4: transient verification; 5/6: unresolved verification.
      // 7/8: pre-persist failure with transient/persistent read failure.
      if (scenario == 0U) {
        fail_wifi_read_from = 1U;
        fail_wifi_read_count = 1U;
      } else if (scenario >= 3U) {
        fail_wifi_read_from = 2U;
        fail_wifi_read_count = scenario == 5U || scenario == 6U || scenario == 8U ? 3U : 1U;
      }
      failCommit(scenario == 1U || scenario == 2U || scenario == 4U || scenario == 6U ||
                         scenario >= 7U
                     ? 1U
                     : 0U,
                 scenario != 1U && scenario < 7U);
      LocalWifiStoreResult outcome{};
      if (kind == 0U) {
        profile.mode = LocalWifiMode::ApSta;
        outcome = store.saveProfile(profile);
      } else if (kind == 1U) {
        setup.password.fill('y');
        outcome = store.saveSetupAp(setup);
      } else {
        outcome = store.saveInternetTime(true);
      }
      const auto expected = scenario <= 1U || scenario == 7U ? LocalWifiStoreResult::Unavailable
                            : scenario == 5U || scenario == 6U || scenario == 8U
                                ? LocalWifiStoreResult::Indeterminate
                                : LocalWifiStoreResult::Ok;
      assert(outcome == expected);
      const auto decision = localWifiPersistenceDecision(outcome);
      assert(decision == (scenario <= 1U || scenario == 7U ? LocalWifiPersistenceDecision::Reject
                          : scenario == 5U || scenario == 6U || scenario == 8U
                              ? LocalWifiPersistenceDecision::Hold
                              : LocalWifiPersistenceDecision::Saved));
      assert(commit_counter == (scenario == 0U ? 0U : 1U));
      if (scenario == 5U || scenario == 6U || scenario == 8U)
        assert(wifi_reads == 4U);
      reboot();
      fail_wifi_read_count = 0U;
      const bool changed = scenario >= 2U && scenario <= 6U;
      LocalWifiProfile loaded{};
      RuntimeWifiConfig loaded_ap{};
      bool enabled{};
      assert(store.loadProfile(loaded) == LocalWifiStoreResult::Ok);
      assert(store.loadSetupAp(loaded_ap) == LocalWifiStoreResult::Ok);
      assert(store.loadInternetTime(enabled) == LocalWifiStoreResult::Ok);
      assert(loaded.mode == (kind == 0U && changed ? LocalWifiMode::ApSta : LocalWifiMode::Sta));
      assert(loaded_ap.password[0] == (kind == 1U && changed ? 'y' : 'x'));
      assert(enabled == (kind == 2U && changed));
      assert(persistent["gb_outstate"] == baseline.at("gb_outstate"));
      for (const auto& entry : baseline.at("gb_wifi")) {
        const char* changed_key = kind == 0U ? "profile_v1" : kind == 1U ? "setup_v2" : "time_v1";
        if (!changed || entry.first != changed_key)
          assert(persistent.at("gb_wifi").at(entry.first) == entry.second);
      }
    }
  }
  // Missing prior verified missing after a failed first write.
  reset();
  LocalWifiNvsStore store;
  failCommit(1U, false);
  assert(store.saveInternetTime(false) == LocalWifiStoreResult::Unavailable);
  assert(!hasKey("gb_wifi", "time_v1"));
  failCommit(0U, false);
  assert(store.saveInternetTime(false) == LocalWifiStoreResult::Ok);
  assert(commit_counter == 1U);
  assert(store.saveInternetTime(false) == LocalWifiStoreResult::Ok);
  assert(commit_counter == 1U);
}

#ifdef BLOOMML_P1_PRODUCT_INTEGRATION
#include "product_integration_cases.h"
#endif

void testPhysicalIdentityStore() {
  using Store = profile::ShellyIdentityStore;
  using Result = Store::Result;
  reset();
  profile::IpoProfileNvsJournal journal;
  seededGeneration1(journal);
  const auto baseline = persistent;
  Store store;
  runtime::ShellyReadOnlyTargets a{}, actual{};
  assert(store.load(actual) == Result::Missing);
  a.count = 1U;
  a.locations[0] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 4, 2, false}};
  assert(store.save(a) == Result::Ok);
  const auto commits = commit_counter;
  assert(store.save(a) == Result::Ok && commit_counter == commits);
  reboot();
  assert(store.load(actual) == Result::Ok && actual.count == 1U);
  assert(Store::contains(actual, a.locations[0]) && !actual.locations[0].channel.actuator);
  auto replacement = a;
  replacement.locations[0].channel.mac[5] = 6U;
  assert(!Store::contains(actual, replacement.locations[0]));
  auto forbidden = a;
  forbidden.locations[0].channel.actuator = true;
  assert(store.save(forbidden) == Result::Invalid);
  failCommit(1U, false);
  assert(store.save(replacement) == Result::Unavailable);
  reboot();
  assert(store.load(actual) == Result::Ok && Store::contains(actual, a.locations[0]));
  failCommit(1U, true);
  assert(store.save(replacement) == Result::Ok);
  reboot();
  assert(store.load(actual) == Result::Ok && Store::contains(actual, replacement.locations[0]));
  failCommit(0U, false);
  assert(store.save({}) == Result::Ok && store.load(actual) == Result::Ok && actual.count == 0U);
  assert(persistent["gb_ipoprof"] == baseline.at("gb_ipoprof"));
  corrupt("gb_ipoident", "shelly_v1");
  assert(store.load(actual) == Result::Invalid && actual.count == 0U);
  assert(store.save(a) == Result::Invalid);
}

void testPhysicalProfileSeal() {
  using namespace growbox::ipo;
  reset();
  profile::ShellyIdentityStore store;
  runtime::ShellyReadOnlyTargets pins{};
  pins.count = 1U;
  pins.locations[0] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 4, 2, false}};
  assert(store.save(pins) == profile::ShellyIdentityStore::Result::Ok);
  profile::NeutralClimateProfile draft{};
  auto& inv = draft.inventory;
  inv.device_count = inv.actuator_count = 1U;
  inv.devices[0] = {1U, Driver::ShellySwitchMeter,
                    encodeShellyLocator({pins.locations[0].ipv4, 2U}), true};
  inv.actuators[0] = {2U, 1U, Channel::Switch, OutputRole::Heater, true, 0U, 0U};
  profile::DurableIpoProfile first{}, second{};
  assert(profile::makeNeutralDraftRecord(draft, 1U, first));
  assert(validateGraph(first.graph) == GraphStatus::MissingCo2Safety);
  assert(buildOutputPlan(static_cast<const Inventory&>(first.graph)).valid());
  assert(!store.profileMatches(first, pins));
  assert(!store.sealProfile(first, {}));
  assert(store.sealProfile(first, pins));
  assert(store.profileMatches(first, pins));
  assert(profile::sameNeutralInventory(first.graph, first.graph));
  auto changed_inventory = first.graph;
  assert(changed_inventory.actuator_count > 0);
  changed_inventory.actuators[0].min_on_ms += 1U;
  assert(!profile::sameNeutralInventory(first.graph, changed_inventory));
  changed_inventory = first.graph;
  changed_inventory.devices[0].physical_locator ^= 1U;
  assert(!profile::sameNeutralInventory(first.graph, changed_inventory));
  profile::EncodedIpoProfile wire{};
  assert(profile::encodeIpoProfile(first, wire) == profile::IpoProfileCodecStatus::Ok);
  assert(persistent.at("gb_ipoident").at("profile_odd").size() ==
         profile::ShellyIdentityStore::kSealHeaderBytes + wire.size +
             profile::ShellyIdentityStore::Wire{}.size());
  assert(persistent.at("gb_ipoident").at("profile_odd").size() <
         profile::ShellyIdentityStore::kMaximumSealBytes);
  const auto commits = commit_counter;
  assert(store.sealProfile(first, pins) && commit_counter == commits);
  draft.schedule.day.temperature_c += 1.0F;
  assert(profile::makeNeutralDraftRecord(draft, 2U, second));
  assert(!store.profileMatches(second, pins));
  failCommit(1U, false);
  assert(!store.sealProfile(second, pins));
  reboot();
  assert(store.profileMatches(first, pins) && !store.profileMatches(second, pins));
  failCommit(1U, true);
  assert(store.sealProfile(second, pins)); // ambiguous commit: exact durable readback
  reboot();
  fail_commit_number = 0U;
  fail_after_persist = false;
  assert(store.profileMatches(first, pins) && store.profileMatches(second, pins));
  auto changed = pins;
  changed.locations[0].channel.mac[5] = 9U;
  assert(store.save(changed) == profile::ShellyIdentityStore::Result::Ok);
  assert(!store.profileMatches(first, pins) && !store.profileMatches(first, changed));
  assert(!store.profileMatches(second, changed));
  // An explicit new Apply+Save may select the replacement. The old seal
  // remains nonmatching; no automatic authorization follows the IP address.
  auto replacement = second;
  replacement.generation = 3U;
  assert(store.sealProfile(replacement, changed));
  assert(store.profileMatches(replacement, changed) && !store.profileMatches(second, changed));
  assert(store.save(pins) == profile::ShellyIdentityStore::Result::Ok);
  assert(store.profileMatches(second, pins) && !store.profileMatches(replacement, pins));
  assert(store.save(changed) == profile::ShellyIdentityStore::Result::Ok);
  corrupt("gb_ipoident", "profile_odd");
  assert(!store.profileMatches(replacement, changed));
  profile::NeutralClimateProfile empty{};
  profile::DurableIpoProfile sensor{};
  assert(profile::makeNeutralDraftRecord(empty, 3U, sensor));
  assert(store.profileMatches(sensor, {}) && store.sealProfile(sensor, {}));
}

int main(int argc, char** argv) {
#ifdef BLOOMML_P1_PRODUCT_INTEGRATION
  if (argc == 2) {
    testProductIntegration(argv[1]);
    return 0;
  }
#else
  (void)argc;
  (void)argv;
#endif
  testPhysicalIdentityStore();
  testPhysicalProfileSeal();
  testWifiWriteVerification();
  testInternetTimeStore();
  testLocalWifiStore();
  testStoreRebootAndIsolatedRollback();
  testTwoPhaseBeforeFlipKeepsPrevious();
  testAfterFlipRequiresRollback();
  testInterruptedFirstEverWrite();
  testCorruptSelectionBackupAndBothSlots();
  testNeutralDraftUsesExistingJournal();
  testConflictAndRollbackGuards();
  testRejectUnsupportedVersion();
  return 0;
}
