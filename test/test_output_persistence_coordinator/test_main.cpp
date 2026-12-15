#include "climate/output/lifecycle/OutputLifecycleExecutor.h"
#include "climate/output/lifecycle/OutputSupervisorLifecycle.h"
#include "climate/output/persistence/OutputPersistenceCoordinator.h"

#include <array>
#include <cassert>
#include <cstddef>

namespace {
namespace output = growbox::app::output;

class FakeBackend final : public output::OutputPersistenceBackend {
public:
  output::OutputPersistenceBackendStatus read(output::OutputPersistenceBlob& output_blob,
                                              std::size_t& output_size) noexcept override {
    ++read_count;
    if (read_status != output::OutputPersistenceBackendStatus::Ok) {
      output_blob = {};
      output_size = 0U;
      return read_status;
    }
    output_blob = blob;
    output_size = stored_size;
    return output::OutputPersistenceBackendStatus::Ok;
  }

  output::OutputPersistenceBackendStatus
  write(const output::OutputPersistenceBlob& input_blob) noexcept override {
    ++write_count;
    if (write_status != output::OutputPersistenceBackendStatus::Ok) {
      return write_status;
    }
    blob = input_blob;
    stored_size = blob.bytes.size();
    read_status = output::OutputPersistenceBackendStatus::Ok;
    return output::OutputPersistenceBackendStatus::Ok;
  }

  output::OutputPersistenceBackendStatus read_status =
      output::OutputPersistenceBackendStatus::NotFound;
  output::OutputPersistenceBackendStatus write_status = output::OutputPersistenceBackendStatus::Ok;
  output::OutputPersistenceBlob blob{};
  std::size_t stored_size = 0U;
  unsigned read_count = 0U;
  unsigned write_count = 0U;
};

class CapturingTransport final : public output::OutputTransport {
public:
  output::TxResult send(const output::OutputCommand& command) noexcept override {
    if (count < commands.size()) {
      commands[count] = command;
    }
    ++count;
    return {output::TransportStatus::Completed, output::TransportError::None};
  }

  bool saw(output::OutputEndpointId endpoint, output::BinaryOutputState state) const noexcept {
    const std::size_t bounded = count < commands.size() ? count : commands.size();
    for (std::size_t index = 0U; index < bounded; ++index) {
      if (commands[index].endpoint == endpoint && commands[index].state == state) {
        return true;
      }
    }
    return false;
  }

  std::array<output::OutputCommand, 8U> commands{};
  std::size_t count = 0U;
};

output::OutputPolicyConfig safePolicy() {
  return output::makeSafeDefaultOutputPolicyConfig(1U, 2U, 3U);
}

output::OutputStateStore configuredStateStore() {
  output::OutputStateStore state;
  const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{1U, 2U, 3U};
  assert(state.configure(endpoints, 3U));
  return state;
}

output::OutputCommand command(output::OutputEndpointId endpoint, output::BinaryOutputState state) {
  output::OutputCommand value{};
  value.endpoint = endpoint;
  value.state = state;
  value.source = output::OutputSource::Climate;
  value.reason = output::OutputReason::ClimateDecision;
  value.sequence = 1U;
  return value;
}

output::ScheduleIntent lampOffSchedule() {
  output::ScheduleIntent schedule{};
  schedule.metadata.sequence = 1U;
  schedule.metadata.source = output::OutputSource::Schedule;
  schedule.metadata.reason = output::OutputReason::ScheduleRequest;
  assert(output::setEndpointIntent(schedule.endpoints[0], 2U, 0.0F));
  return schedule;
}

output::OutputSupervisorResolverConfig resolverConfig() {
  output::OutputSupervisorResolverConfig config{};
  config.endpoints[0] = {1U, nullptr};
  config.endpoints[1] = {2U, nullptr};
  config.endpoints[2] = {3U, nullptr};
  config.count = 3U;
  return config;
}

void testV1MigrationWritesV2ExactlyOnce() {
  FakeBackend backend;
  const std::uint8_t legacy[] = {
      71U, 79U, 80U, 49U, 1U, 0U, 134U, 0U, 113U, 125U, 223U, 74U, 1U, 0U, 3U, 1U, 1U, 0U, 0U, 1U,
      1U,  0U,  0U,  0U,  0U, 1U, 1U,   1U, 1U,   0U,   0U,   0U,  0U, 1U, 1U, 1U, 1U, 0U, 0U, 0U,
      0U,  1U,  1U,  1U,  1U, 0U, 0U,   0U, 0U,   1U,   1U,   2U,  0U, 1U, 1U, 0U, 0U, 0U, 0U, 0U,
      1U,  1U,  3U,  0U,  0U, 0U, 0U,   0U, 1U,   1U,   1U,   0U,  0U, 0U, 0U, 0U, 1U, 1U, 1U, 0U,
      0U,  0U,  0U,  0U,  1U, 1U, 3U,   0U, 2U,   1U,   2U,   0U,  0U, 0U, 0U, 1U, 1U, 1U, 2U, 0U,
      0U,  0U,  0U,  1U,  1U, 1U, 2U,   0U, 0U,   0U,   0U,   1U,  1U, 1U, 2U, 0U, 0U, 0U, 0U, 1U,
      1U,  3U,  1U,  0U,  1U, 1U, 2U,   0U, 0U,   0U,   3U,   0U,  0U, 0U};
  for (std::size_t i = 0; i < sizeof(legacy); ++i)
    backend.blob.bytes[i] = legacy[i];
  backend.stored_size = sizeof(legacy);
  backend.read_status = output::OutputPersistenceBackendStatus::Ok;
  output::OutputPersistenceStore store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(store);
  const auto init = coordinator.initialize(state);
  assert(init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(init.load.legacy_format && init.restored_command_truth);
  assert(state.find(1U)->physical.state == output::PhysicalOutputState::Unknown);
  assert(backend.write_count == 0U);
  backend.write_status = output::OutputPersistenceBackendStatus::WriteFailed;
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::StoreError);
  backend.write_status = output::OutputPersistenceBackendStatus::Ok;
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.stored_size == output::kOutputPersistenceEncodedSize);
  assert(backend.blob.bytes[4] == 2U);
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Unchanged);
  assert(backend.write_count == 2U);
}

void testStoredRoleRemapFailsBeforeAnyRestore() {
  FakeBackend backend;
  auto policy = safePolicy();
  const auto first = policy.endpoints[0].role;
  policy.endpoints[0].role = policy.endpoints[2].role;
  policy.endpoints[2].role = first;
  output::OutputPersistenceSnapshot snapshot{};
  assert(output::makeSafeOutputPersistenceSnapshot(policy, snapshot));
  snapshot.commands[0].has_last_successful_command = true;
  snapshot.commands[0].state = output::BinaryOutputState::On;
  output::OutputPersistenceStore store(backend, safePolicy());
  assert(store.save(snapshot) == output::OutputPersistenceStoreStatus::Ok);
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(store);
  const auto result = coordinator.initialize(state);
  assert(result.status == output::OutputPersistenceCoordinatorStatus::InvalidPolicy);
  assert(!coordinator.valid() && !result.restored_command_truth);
  assert(!state.find(snapshot.commands[0].endpoint)->has_successful_command);
}

void testSuccessfulCommandWritesOnceAndRestoresWithoutAttempt() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  const auto init = coordinator.initialize(state);
  assert(init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(coordinator.valid());
  assert(!init.restored_command_truth);

  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);
  for (unsigned index = 0U; index < 20U; ++index) {
    assert(coordinator.syncFromStateStore(state, true) ==
           output::OutputPersistenceCoordinatorStatus::Unchanged);
  }
  assert(backend.write_count == 1U);

  output::OutputPersistenceStore persistence_store_after_reboot(backend, safePolicy());
  auto reboot_state = configuredStateStore();
  output::OutputPersistenceCoordinator rebooted(persistence_store_after_reboot);
  const auto reboot_init = rebooted.initialize(reboot_state);
  assert(reboot_init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(reboot_init.restored_command_truth);
  const auto* restored = reboot_state.find(1U);
  assert(restored != nullptr);
  assert(restored->has_successful_command);
  assert(restored->last_successful_command.state == output::BinaryOutputState::On);
  assert(restored->last_successful_command.source == output::OutputSource::None);
  assert(restored->last_successful_ms == 0U);
  assert(!restored->has_attempt);
  assert(!restored->physical.has_independent_feedback);
}

void testMissingBlobIsPersistedOnFirstSync() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);

  const auto init = coordinator.initialize(state);
  assert(init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(init.load.status == output::OutputPersistenceStoreStatus::DefaultedNotFound);
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);
  assert(coordinator.writeSuccessCount() == 1U);
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Unchanged);
  assert(backend.write_count == 1U);
}

void testCorruptBlobIsRepairedOnFirstSync() {
  FakeBackend backend;
  output::OutputPersistenceStore seed_store(backend, safePolicy());
  auto seed_state = configuredStateStore();
  output::OutputPersistenceCoordinator seed(seed_store);
  assert(seed.initialize(seed_state).status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(seed.syncFromStateStore(seed_state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);

  backend.blob.bytes[20U] ^= 0x55U;

  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  const auto init = coordinator.initialize(state);
  assert(init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(init.load.status == output::OutputPersistenceStoreStatus::DefaultedDecodeError);
  assert(init.load.used_safe_defaults);
  assert(!init.restored_command_truth);

  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 2U);

  output::OutputPersistenceStore reboot_store(backend, safePolicy());
  auto reboot_state = configuredStateStore();
  output::OutputPersistenceCoordinator rebooted(reboot_store);
  const auto reboot_init = rebooted.initialize(reboot_state);
  assert(reboot_init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(reboot_init.load.status == output::OutputPersistenceStoreStatus::Ok);
  assert(!reboot_init.load.used_safe_defaults);
  assert(!reboot_init.restored_command_truth);
}

void testFailedTransportDoesNotPersistFalseCommand() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  assert(coordinator.initialize(state).status == output::OutputPersistenceCoordinatorStatus::Ok);

  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Failed, output::TransportError::IoFailure}));
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);

  output::OutputPersistenceStore reboot_store(backend, safePolicy());
  auto reboot_state = configuredStateStore();
  output::OutputPersistenceCoordinator rebooted(reboot_store);
  const auto reboot_init = rebooted.initialize(reboot_state);
  assert(reboot_init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(!reboot_init.restored_command_truth);
}

void testFakeModeCommandTruthIsNotDurable() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  assert(coordinator.initialize(state).status == output::OutputPersistenceCoordinatorStatus::Ok);

  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(coordinator.syncFromStateStore(state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);

  output::OutputPersistenceStore fake_reboot_store(backend, safePolicy());
  auto fake_reboot_state = configuredStateStore();
  output::OutputPersistenceCoordinator fake_rebooted(fake_reboot_store);
  const auto fake_reboot_init = fake_rebooted.initialize(fake_reboot_state);
  assert(fake_reboot_init.status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(!fake_reboot_init.restored_command_truth);

  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 2U);
}

void testBackendReadFailureFailsClosedWithoutWrites() {
  FakeBackend backend;
  backend.read_status = output::OutputPersistenceBackendStatus::ReadFailed;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);

  const auto init = coordinator.initialize(state);
  assert(init.status == output::OutputPersistenceCoordinatorStatus::StoreError);
  assert(init.load.status == output::OutputPersistenceStoreStatus::DefaultedBackendError);
  assert(!coordinator.valid());
  assert(backend.write_count == 0U);

  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::InvalidPolicy);
  assert(backend.write_count == 0U);
}

void testFailedWriteRetriesSameSnapshotAfterBackendRecovery() {
  FakeBackend backend;
  backend.write_status = output::OutputPersistenceBackendStatus::WriteFailed;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  assert(coordinator.initialize(state).status == output::OutputPersistenceCoordinatorStatus::Ok);

  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::StoreError);
  assert(backend.write_count == 1U);
  assert(coordinator.writeAttemptCount() == 1U);
  assert(coordinator.writeSuccessCount() == 0U);

  backend.write_status = output::OutputPersistenceBackendStatus::Ok;
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 2U);
  assert(coordinator.writeAttemptCount() == 2U);
  assert(coordinator.writeSuccessCount() == 1U);

  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Unchanged);
  assert(backend.write_count == 2U);
}

void testPolicyChangeWritesOnlyWhenChanged() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  assert(coordinator.initialize(state).status == output::OutputPersistenceCoordinatorStatus::Ok);

  auto policy = coordinator.policy();
  policy.endpoints[0]
      .lifecycle[output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Recovery)]
      .delay_ms = 500U;
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
  assert(coordinator.applyPolicy(policy, state, false) ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(backend.write_count == 1U);
  assert(coordinator.applyPolicy(policy, state, false) ==
         output::OutputPersistenceCoordinatorStatus::Unchanged);
  assert(backend.write_count == 1U);
}

bool runRestoreLifecycle(const output::OutputPolicyConfig& policy, output::OutputStateStore& state,
                         bool expect_retransmit) {
  output::OutputSupervisorLifecycle lifecycle(policy);
  assert(lifecycle.valid());
  assert(lifecycle.apply(output::OutputLifecycleCommand::BeginArming).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  const auto disabled = lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation);
  assert(disabled.status == output::OutputLifecycleTransitionStatus::Applied);

  CapturingTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, state, resolverConfig());
  assert(executor.valid());
  assert(executor.start(disabled, 100U, lampOffSchedule()));
  for (unsigned tick = 0U; tick < 5U && executor.active(); ++tick) {
    executor.tick(100U);
  }
  assert(!executor.active());
  const bool saw_restore = transport.saw(1U, output::BinaryOutputState::On);
  assert(saw_restore == expect_retransmit);
  return saw_restore;
}

void testRestoreLastCommandHonorsRetransmitPolicyAcrossReboot() {
  FakeBackend backend;
  output::OutputPersistenceStore persistence_store(backend, safePolicy());
  auto state = configuredStateStore();
  output::OutputPersistenceCoordinator coordinator(persistence_store);
  assert(coordinator.initialize(state).status == output::OutputPersistenceCoordinatorStatus::Ok);
  assert(state.recordAttempt(command(1U, output::BinaryOutputState::On), 100U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(coordinator.syncFromStateStore(state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);

  auto policy = coordinator.policy();
  auto& restore = policy.endpoints[0].lifecycle[output::outputLifecycleEventIndex(
      output::OutputLifecycleEvent::AutomationOff)];
  restore.action = output::OutputPolicyAction::RestoreLastCommand;
  restore.retransmit = true;
  restore.max_retries = 1U;
  assert(coordinator.applyPolicy(policy, state, true) ==
         output::OutputPersistenceCoordinatorStatus::Ok);

  output::OutputPersistenceStore reboot_store(backend, safePolicy());
  auto reboot_state = configuredStateStore();
  output::OutputPersistenceCoordinator rebooted(reboot_store);
  assert(rebooted.initialize(reboot_state).status ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  assert(runRestoreLifecycle(rebooted.policy(), reboot_state, true));

  output::OutputPersistenceStore second_reboot_store(backend, safePolicy());
  auto second_state = configuredStateStore();
  output::OutputPersistenceCoordinator second_reboot(second_reboot_store);
  assert(second_reboot.initialize(second_state).status ==
         output::OutputPersistenceCoordinatorStatus::Ok);
  auto no_retransmit_policy = second_reboot.policy();
  no_retransmit_policy.endpoints[0]
      .lifecycle[output::outputLifecycleEventIndex(output::OutputLifecycleEvent::AutomationOff)]
      .retransmit = false;
  assert(output::validateOutputPolicyConfig(no_retransmit_policy) ==
         output::OutputPolicyConfigStatus::Ok);
  runRestoreLifecycle(no_retransmit_policy, second_state, false);
}

} // namespace

int main() {
  testV1MigrationWritesV2ExactlyOnce();
  testStoredRoleRemapFailsBeforeAnyRestore();
  testSuccessfulCommandWritesOnceAndRestoresWithoutAttempt();
  testMissingBlobIsPersistedOnFirstSync();
  testCorruptBlobIsRepairedOnFirstSync();
  testFailedTransportDoesNotPersistFalseCommand();
  testFakeModeCommandTruthIsNotDurable();
  testBackendReadFailureFailsClosedWithoutWrites();
  testFailedWriteRetriesSameSnapshotAfterBackendRecovery();
  testPolicyChangeWritesOnlyWhenChanged();
  testRestoreLastCommandHonorsRetransmitPolicyAcrossReboot();
  return 0;
}
