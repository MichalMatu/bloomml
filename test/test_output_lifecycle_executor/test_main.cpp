#include "climate/output/lifecycle/OutputLifecycleExecutor.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

namespace output = growbox::app::output;
constexpr output::OutputEndpointId kFan = 1U;
constexpr output::OutputEndpointId kLamp = 2U;
constexpr output::OutputEndpointId kHumidifier = 3U;

class ScriptedTransport final : public output::OutputTransport {
public:
  std::array<output::TxResult, 16U> scripted{};
  std::array<output::OutputCommand, 16U> sent{};
  std::size_t scripted_count = 0U;
  std::size_t scripted_index = 0U;
  std::size_t sent_count = 0U;

  output::TxResult send(const output::OutputCommand& command) noexcept override {
    assert(sent_count < sent.size());
    sent[sent_count++] = command;
    if (scripted_index < scripted_count) {
      return scripted[scripted_index++];
    }
    return {output::TransportStatus::Completed, output::TransportError::None};
  }
};

output::OutputPolicyConfig makePolicy() {
  auto policy = output::makeSafeDefaultOutputPolicyConfig(kFan, kLamp, kHumidifier);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
  return policy;
}

output::OutputStateStore makeStore() {
  output::OutputStateStore store;
  const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{
      kFan, kLamp, kHumidifier};
  assert(store.configure(endpoints, 3U));
  return store;
}

output::OutputSupervisorResolverConfig
makeResolverConfig(output::BinaryActuatorPolicy& fan, output::BinaryActuatorPolicy& humidifier) {
  output::OutputSupervisorResolverConfig config{};
  config.endpoints[0] = {kFan, &fan};
  config.endpoints[1] = {kLamp, nullptr};
  config.endpoints[2] = {kHumidifier, &humidifier};
  config.count = 3U;
  return config;
}

void noCommand(output::OutputLifecycleActionPolicy& action, std::uint8_t order) {
  action.action = output::OutputPolicyAction::NoCommand;
  action.order = order;
  action.delay_ms = 0U;
  action.retransmit = false;
  action.max_retries = 0U;
}

output::OutputLifecycleTransitionReport beginBoot(output::OutputSupervisorLifecycle& lifecycle) {
  const auto transition = lifecycle.apply(output::OutputLifecycleCommand::BeginArming);
  assert(transition.status == output::OutputLifecycleTransitionStatus::Applied);
  assert(transition.has_policy_event);
  assert(transition.policy_event == output::OutputLifecycleEvent::Boot);
  return transition;
}

void reachAutomatic(output::OutputSupervisorLifecycle& lifecycle) {
  const auto arming = lifecycle.apply(output::OutputLifecycleCommand::BeginArming);
  assert(arming.status == output::OutputLifecycleTransitionStatus::Applied);
  const auto ready = lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded);
  assert(ready.after == output::SupervisorMode::Automatic);
}

void testAllSupportedEndpointCountsBootSafe() {
  for (std::size_t count = 1; count <= output::kOutputEndpointCapacity; ++count) {
    output::OutputPolicyConfig policy{};
    policy.count = static_cast<std::uint8_t>(count);
    output::OutputSupervisorResolverConfig config{};
    config.count = count;
    std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{};
    for (std::size_t i = 0; i < count; ++i) {
      endpoints[i] = static_cast<output::OutputEndpointId>(20U + i);
      policy.endpoints[i].endpoint = endpoints[i];
      policy.endpoints[i].role = static_cast<output::OutputEndpointRole>(i);
      for (auto& action : policy.endpoints[i].lifecycle)
        action.order = static_cast<std::uint8_t>(i);
      config.endpoints[i] = {endpoints[i], nullptr};
    }
    assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
    output::OutputStateStore state;
    assert(state.configure(endpoints, count));
    output::OutputSupervisorLifecycle lifecycle(policy);
    ScriptedTransport transport;
    output::OutputLifecycleExecutor executor(policy, lifecycle, transport, state, config);
    assert(executor.start(beginBoot(lifecycle), 100U));
    for (std::size_t i = 0; i < count; ++i) {
      const auto result = executor.tick(100U);
      assert(transport.sent_count == i + 1U);
      assert(transport.sent[i].endpoint == endpoints[i]);
      assert(transport.sent[i].state == output::BinaryOutputState::Off);
      assert(state.find(endpoints[i])->physical.state == output::PhysicalOutputState::Unknown);
      assert(result.status == (i + 1U == count ? output::OutputLifecycleExecutionStatus::Completed
                                               : output::OutputLifecycleExecutionStatus::Pending));
    }
  }
}

void testOrderedZeroDelayExecutesOneStepPerTick() {
  auto policy = makePolicy();
  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  assert(executor.valid());

  const auto transition = beginBoot(lifecycle);
  assert(executor.start(transition, 100U));
  auto report = executor.tick(100U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Pending);
  assert(transport.sent_count == 1U && transport.sent[0].endpoint == kLamp);
  report = executor.tick(100U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Pending);
  assert(transport.sent_count == 2U && transport.sent[1].endpoint == kFan);
  report = executor.tick(100U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 3U && transport.sent[2].endpoint == kHumidifier);
  assert(fan.known() && fan.state() == output::BinaryOutputState::Off);
  assert(humidifier.known() && humidifier.state() == output::BinaryOutputState::Off);
}

void testDelayedStepIsNotEarlyAcrossMonotonicWrap() {
  auto policy = makePolicy();
  policy.endpoints[1]
      .lifecycle[output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Boot)]
      .delay_ms = 20U;
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));

  const std::uint64_t start = std::numeric_limits<std::uint64_t>::max() - 10U;
  assert(executor.start(beginBoot(lifecycle), start));
  assert(executor.tick(start).status == output::OutputLifecycleExecutionStatus::Pending);
  assert(transport.sent_count == 0U);
  assert(executor.tick(8U).status == output::OutputLifecycleExecutionStatus::Pending);
  assert(transport.sent_count == 0U);
  assert(executor.tick(9U).status == output::OutputLifecycleExecutionStatus::Pending);
  assert(transport.sent_count == 1U && transport.sent[0].endpoint == kLamp);
}

void testRetryDoesNotAdvanceBinaryTruthUntilSuccess() {
  auto policy = makePolicy();
  const std::size_t boot = output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Boot);
  noCommand(policy.endpoints[1].lifecycle[boot], 0U);
  policy.endpoints[0].lifecycle[boot].action = output::OutputPolicyAction::ForceOn;
  policy.endpoints[0].lifecycle[boot].order = 1U;
  policy.endpoints[0].lifecycle[boot].max_retries = 1U;
  noCommand(policy.endpoints[2].lifecycle[boot], 2U);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);

  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  transport.scripted_count = 2U;
  transport.scripted[0] = {output::TransportStatus::Failed, output::TransportError::IoFailure};
  transport.scripted[1] = {output::TransportStatus::Completed, output::TransportError::None};
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));

  assert(executor.start(beginBoot(lifecycle), 1'000U));
  auto report = executor.tick(1'000U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Pending);
  assert(report.current_attempts == 1U);
  assert(!fan.known());
  assert(store.find(kFan)->has_attempt);
  assert(!store.find(kFan)->has_successful_command);

  report = executor.tick(1'001U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 2U);
  assert(fan.known() && fan.state() == output::BinaryOutputState::On);
  assert(store.find(kFan)->has_successful_command);
  assert(store.find(kFan)->last_successful_command.state == output::BinaryOutputState::On);
  assert(store.find(kFan)->physical.state == output::PhysicalOutputState::Unknown);
}

void testRetryExhaustionEntersBoundedFaultContainment() {
  auto policy = makePolicy();
  policy.max_transition_failures = 1U;
  const std::size_t boot = output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Boot);
  const std::size_t fault = output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Fault);
  noCommand(policy.endpoints[1].lifecycle[boot], 0U);
  policy.endpoints[0].lifecycle[boot].action = output::OutputPolicyAction::ForceOn;
  policy.endpoints[0].lifecycle[boot].order = 1U;
  policy.endpoints[0].lifecycle[boot].max_retries = 2U;
  noCommand(policy.endpoints[2].lifecycle[boot], 2U);
  noCommand(policy.endpoints[1].lifecycle[fault], 0U);
  noCommand(policy.endpoints[0].lifecycle[fault], 1U);
  noCommand(policy.endpoints[2].lifecycle[fault], 2U);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);

  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  transport.scripted_count = 3U;
  for (std::size_t index = 0U; index < transport.scripted_count; ++index) {
    transport.scripted[index] = {output::TransportStatus::Failed,
                                 output::TransportError::IoFailure};
  }
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));

  assert(executor.start(beginBoot(lifecycle), 2'000U));
  assert(executor.tick(2'000U).status == output::OutputLifecycleExecutionStatus::Pending);
  assert(executor.tick(2'001U).status == output::OutputLifecycleExecutionStatus::Pending);
  auto report = executor.tick(2'002U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Pending);
  assert(report.containment_active);
  assert(report.event == output::OutputLifecycleEvent::Fault);
  assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
  assert(transport.sent_count == 3U);
  report = executor.tick(2'003U);
  assert(report.status == output::OutputLifecycleExecutionStatus::FaultLocked);
  assert(!report.active);
  assert(transport.sent_count == 3U);
  assert(!fan.known());
}

// A failed endpoint must not prevent the remaining configured fault actions.
void testFaultContainmentContinuesAfterEndpointExhaustion() {
  auto policy = makePolicy();
  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  transport.scripted_count = 2U;
  for (std::size_t i = 0; i < transport.scripted_count; ++i) {
    transport.scripted[i] = {output::TransportStatus::Failed, output::TransportError::IoFailure};
  }
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  reachAutomatic(lifecycle);
  const auto transition = lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(executor.start(transition, 3000U));
  assert(executor.tick(3000U).active);
  const auto failed = executor.tick(3001U);
  assert(failed.active && failed.containment_active && failed.terminal_failures == 1U);
  assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
  assert(transport.sent_count == 2U);
  assert(!store.find(kLamp)->has_successful_command);
  assert(executor.tick(3002U).active);
  const auto done = executor.tick(3003U);
  assert(!done.active && done.status == output::OutputLifecycleExecutionStatus::FaultLocked);
  assert(done.terminal_failures == 1U);
  assert(transport.sent_count == 4U);
  assert(transport.sent[0].endpoint == kLamp && transport.sent[1].endpoint == kLamp);
  assert(transport.sent[2].endpoint == kFan && transport.sent[3].endpoint == kHumidifier);
  for (std::size_t i = 0; i < transport.sent_count; ++i) {
    assert(transport.sent[i].state == output::BinaryOutputState::Off);
    assert(transport.sent[i].reason == output::OutputReason::FaultContainment);
    assert(store.find(transport.sent[i].endpoint)->physical.state ==
           output::PhysicalOutputState::Unknown);
  }
  assert(executor.tick(3004U).status == output::OutputLifecycleExecutionStatus::FaultLocked);
  assert(transport.sent_count == 4U);
}

void testAutomationOffApplyScheduleUsesLifecycleCommandTruth() {
  auto policy = makePolicy();
  const std::size_t off =
      output::outputLifecycleEventIndex(output::OutputLifecycleEvent::AutomationOff);
  noCommand(policy.endpoints[0].lifecycle[off], 1U);
  noCommand(policy.endpoints[2].lifecycle[off], 2U);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);

  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  reachAutomatic(lifecycle);
  const auto transition = lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation);
  assert(transition.after == output::SupervisorMode::Disabled);

  output::ScheduleIntent schedule{};
  assert(output::setEndpointIntent(schedule.endpoints[0], kLamp, 1.0F));
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  assert(executor.start(transition, 3'000U, schedule));
  const auto report = executor.tick(3'000U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 1U);
  assert(transport.sent[0].endpoint == kLamp);
  assert(transport.sent[0].state == output::BinaryOutputState::On);
  assert(transport.sent[0].source == output::OutputSource::Lifecycle);
  assert(store.find(kLamp)->has_successful_command);
  assert(store.find(kLamp)->physical.state == output::PhysicalOutputState::Unknown);
}

// A fault can arrive from another existing lifecycle caller after the
// automation-off plan is built. That plan may contain a scheduled ON.
void testFaultInvalidatesPendingLifecycleGeneration() {
  auto policy = makePolicy();
  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  reachAutomatic(lifecycle);
  const auto transition = lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation);
  output::ScheduleIntent schedule{};
  assert(output::setEndpointIntent(schedule.endpoints[0], kLamp, 1.0F));
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  assert(executor.start(transition, 3000U, schedule));
  const auto fault = lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(fault.after == output::SupervisorMode::FaultLocked);
  const auto replaced = executor.tick(3000U);
  assert(transport.sent_count == 0U); // never dispatch an invalidated ON
  assert(replaced.active && replaced.containment_active);
  assert(replaced.event == output::OutputLifecycleEvent::Fault);
  for (unsigned i = 0U; i < 8U && executor.active(); ++i)
    (void)executor.tick(3001U + i);
  assert(!executor.active() && transport.sent_count == 3U);
  assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
  for (std::size_t i = 0U; i < transport.sent_count; ++i) {
    assert(transport.sent[i].state == output::BinaryOutputState::Off);
    assert(transport.sent[i].reason == output::OutputReason::FaultContainment);
    assert(store.find(transport.sent[i].endpoint)->physical.state ==
           output::PhysicalOutputState::Unknown);
  }
}

// An illegal/superseding transition must not allow an old containment plan
// to resume or implicitly unlock automation.
void testInvalidatedContainmentRelatchesWithoutStaleSend() {
  auto policy = makePolicy();
  auto store = makeStore();
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  reachAutomatic(lifecycle);
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  const auto fault = lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(executor.start(fault, 4000U));
  const auto recovery = lifecycle.apply(output::OutputLifecycleCommand::BeginRecovery);
  assert(recovery.after == output::SupervisorMode::Recovering);
  const auto report = executor.tick(4000U);
  assert(transport.sent_count == 0U);
  assert(!report.active && report.status == output::OutputLifecycleExecutionStatus::FaultLocked);
  assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
}

void testRecoveryRestoreLastCommandRetransmitsWithoutPhysicalAssumption() {
  auto policy = makePolicy();
  const std::size_t recovery =
      output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Recovery);
  noCommand(policy.endpoints[1].lifecycle[recovery], 0U);
  policy.endpoints[0].lifecycle[recovery].action = output::OutputPolicyAction::RestoreLastCommand;
  policy.endpoints[0].lifecycle[recovery].order = 1U;
  policy.endpoints[0].lifecycle[recovery].retransmit = true;
  policy.endpoints[0].lifecycle[recovery].max_retries = 1U;
  noCommand(policy.endpoints[2].lifecycle[recovery], 2U);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);

  auto store = makeStore();
  output::OutputCommand prior{};
  prior.endpoint = kFan;
  prior.state = output::BinaryOutputState::On;
  prior.source = output::OutputSource::Climate;
  assert(store.recordAttempt(prior, 4'000U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  assert(store.find(kFan)->physical.state == output::PhysicalOutputState::Unknown);

  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  reachAutomatic(lifecycle);
  const auto transition = lifecycle.apply(output::OutputLifecycleCommand::BeginRecovery);
  assert(transition.policy_event == output::OutputLifecycleEvent::Recovery);
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));
  assert(executor.start(transition, 4'100U));
  const auto report = executor.tick(4'100U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 1U);
  assert(transport.sent[0].endpoint == kFan);
  assert(transport.sent[0].state == output::BinaryOutputState::On);
  assert(transport.sent[0].source == output::OutputSource::Lifecycle);
  assert(fan.known() && fan.state() == output::BinaryOutputState::On);
  assert(store.find(kFan)->physical.state == output::PhysicalOutputState::Unknown);
}

void testRetransmitFalseDedupesFromSuccessfulCommandTruth() {
  auto policy = makePolicy();
  const std::size_t boot = output::outputLifecycleEventIndex(output::OutputLifecycleEvent::Boot);
  noCommand(policy.endpoints[1].lifecycle[boot], 0U);
  policy.endpoints[0].lifecycle[boot].action = output::OutputPolicyAction::ForceOff;
  policy.endpoints[0].lifecycle[boot].order = 1U;
  policy.endpoints[0].lifecycle[boot].retransmit = false;
  policy.endpoints[0].lifecycle[boot].max_retries = 0U;
  noCommand(policy.endpoints[2].lifecycle[boot], 2U);
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);

  auto store = makeStore();
  output::OutputCommand prior{};
  prior.endpoint = kFan;
  prior.state = output::BinaryOutputState::Off;
  assert(store.recordAttempt(prior, 5'000U,
                             {output::TransportStatus::Completed, output::TransportError::None}));
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  output::OutputSupervisorLifecycle lifecycle(policy);
  ScriptedTransport transport;
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                           makeResolverConfig(fan, humidifier));

  assert(executor.start(beginBoot(lifecycle), 5'100U));
  const auto report = executor.tick(5'100U);
  assert(report.status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 0U);
  assert(fan.known() && fan.state() == output::BinaryOutputState::Off);
  assert(fan.lastChangeMs() == 5'000U);
}

class ScriptedAsync final : public output::AsyncMaintenanceTransport {
public:
  bool handles(output::OutputEndpointId endpoint) const noexcept override {
    return endpoint == kFan;
  }
  bool admitsLifecycle(output::OutputEndpointId endpoint) const noexcept override {
    return admit && handles(endpoint);
  }
  bool start(const output::AsyncMaintenanceRequest& r) noexcept override {
    assert(!active);
    request = r;
    active = true;
    ++starts;
    return true;
  }
  bool poll(const output::AsyncMaintenanceRequest& r, std::uint64_t,
            output::AsyncMaintenanceCompletion& reply) noexcept override {
    assert(active && output::sameAsyncRequest(request, r));
    ++polls;
    if (!ready)
      return false;
    active = false;
    reply = {request,
             {output::TransportStatus::Completed, output::TransportError::None},
             wrong ? output::PhysicalOutputState::On : output::PhysicalOutputState::Off};
    return true;
  }
  void cancel(const output::AsyncMaintenanceRequest& r) noexcept override {
    assert(output::sameAsyncRequest(request, r));
    active = false;
    ++cancels;
  }
  output::AsyncMaintenanceRequest request{};
  unsigned starts{}, polls{}, cancels{};
  bool admit{true}, active{}, ready{}, wrong{};
};

void testAsyncLifecycleCompletionAndContainment() {
  using Status = output::OutputLifecycleExecutionStatus;
  for (unsigned scenario = 0U; scenario < 5U; ++scenario) {
    auto policy = makePolicy();
    auto store = makeStore();
    output::BinaryActuatorPolicy fan, humidifier;
    output::OutputSupervisorLifecycle lifecycle(policy);
    ScriptedTransport transport;
    ScriptedAsync async;
    output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store,
                                             makeResolverConfig(fan, humidifier), &async);
    assert(executor.start(beginBoot(lifecycle), 100U));
    output::AsyncSupervisorContext live{};
    live.configuration_generation = 5U;
    live.lifecycle_generation = lifecycle.generation();
    live.mode = lifecycle.mode();
    live.endpoints[0] = {kFan, 9U, true};
    auto tick = [&](std::uint64_t now) {
      executor.setAsyncContext(live, now);
      return executor.tick(now);
    };
    assert(tick(100U).active && transport.sent_count == 1U);
    if (scenario == 4U)
      live.endpoints[0].admitted = false;
    auto first = tick(101U);
    assert(transport.sent_count == 1U);
    if (scenario == 4U) {
      assert(!first.async_pending && async.starts == 0U &&
             lifecycle.mode() == output::SupervisorMode::FaultLocked);
      assert(store.find(kFan)->last_transport.status == output::TransportStatus::NotAttempted);
      continue;
    }
    assert(first.async_pending && first.async_endpoint == kFan && async.starts == 1U);
    assert(!store.find(kFan)->has_attempt && !fan.known());
    assert(tick(102U).async_pending && async.polls == 1U);
    if (scenario == 0U) {
      async.ready = true;
      assert(!tick(103U).async_pending);
      assert(store.find(kFan)->has_successful_command && fan.known() && fan.lastChangeMs() == 103U);
      assert(tick(104U).status == Status::Completed && transport.sent_count == 2U);
      continue;
    }
    if (scenario == 1U) {
      ++live.endpoints[0].revision;
      (void)tick(103U);
    } else if (scenario == 2U) {
      async.ready = true;
      async.wrong = true;
      (void)tick(103U);
    } else {
      executor.safetyDeferred(103U);
    }
    assert(lifecycle.mode() == output::SupervisorMode::FaultLocked);
    assert(async.starts == 1U && async.cancels == 1U && !async.active);
    assert(!store.find(kFan)->has_successful_command && !fan.known());
    live.lifecycle_generation = lifecycle.generation();
    live.mode = lifecycle.mode();
    for (unsigned i = 0; i < 10U && executor.active(); ++i)
      (void)tick(104U + i);
    assert(!executor.active() && executor.status() == Status::FaultLocked);
    assert(async.starts == 1U); // never retry the uncertain endpoint
    for (std::size_t i = 0; i < transport.sent_count; ++i)
      assert(transport.sent[i].endpoint != kFan);
  }
}

void testExplicitEmptyLifecycleHasNoCommands() {
  output::OutputPolicyConfig policy{};
  output::OutputSupervisorResolverConfig config{};
  output::OutputStateStore store;
  assert(output::validateOutputPolicyConfig(policy) != output::OutputPolicyConfigStatus::Ok);
  assert(!store.configure({}, 0U));
  policy.configured_empty = config.configured_empty = true;
  assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
  assert(store.configure({}, 0U, true) && store.valid() && store.configuredCount() == 0U);
  ScriptedTransport transport;
  output::OutputSupervisorLifecycle lifecycle(policy);
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store, config);
  assert(executor.valid() && executor.start(beginBoot(lifecycle), 100U));
  assert(executor.tick(100U).status == output::OutputLifecycleExecutionStatus::Completed);
  assert(transport.sent_count == 0U && !store.find(kFan));
  (void)lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded);
  (void)lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation);
  auto next = makePolicy();
  assert(lifecycle.reconfigure(next));
  store = makeStore();
  output::BinaryActuatorPolicy fan, humidifier;
  assert(executor.reconfigure(next, makeResolverConfig(fan, humidifier)));
  assert(executor.start(beginBoot(lifecycle), 200U));
  while (executor.active())
    (void)executor.tick(200U);
  assert(transport.sent_count == 3U);
}
void testQuiescedLifecycleRebind() {
  auto policy = makePolicy();
  auto store = makeStore();
  ScriptedTransport transport;
  output::BinaryActuatorPolicy fan, humidifier;
  auto config = makeResolverConfig(fan, humidifier);
  output::OutputSupervisorLifecycle lifecycle(policy);
  output::OutputLifecycleExecutor executor(policy, lifecycle, transport, store, config);
  assert(executor.valid() && executor.canReconfigure());
  const auto old = lifecycle.apply(output::OutputLifecycleCommand::BeginArming);
  assert(executor.start(old, 100U));
  assert(!executor.canReconfigure() && !lifecycle.canReconfigure());
  while (executor.active())
    (void)executor.tick(100U);
  assert(lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  auto next = output::makeSafeDefaultOutputPolicyConfig(11U, 12U, 13U);
  assert(lifecycle.reconfigure(next));
  const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> ids{11U, 12U, 13U};
  assert(store.configure(ids, 3U));
  config.endpoints[0].endpoint = 11U;
  config.endpoints[1].endpoint = 12U;
  config.endpoints[2].endpoint = 13U;
  assert(executor.reconfigure(next, config));
  assert(!store.find(1U) && !store.find(11U)->has_successful_command);
  assert(transport.sent_count == 3U);
  const auto fresh = lifecycle.apply(output::OutputLifecycleCommand::BeginArming);
  assert(executor.start(fresh, 200U));
  while (executor.active())
    (void)executor.tick(200U);
  assert(transport.sent_count == 6U);
  for (std::size_t i = 3; i < 6; ++i)
    assert(transport.sent[i].endpoint >= 11U && transport.sent[i].endpoint <= 13U);
}

} // namespace

int main() {
  testExplicitEmptyLifecycleHasNoCommands();
  testQuiescedLifecycleRebind();
  testAsyncLifecycleCompletionAndContainment();
  testAllSupportedEndpointCountsBootSafe();
  testOrderedZeroDelayExecutesOneStepPerTick();
  testDelayedStepIsNotEarlyAcrossMonotonicWrap();
  testRetryDoesNotAdvanceBinaryTruthUntilSuccess();
  testRetryExhaustionEntersBoundedFaultContainment();
  testFaultContainmentContinuesAfterEndpointExhaustion();
  testAutomationOffApplyScheduleUsesLifecycleCommandTruth();
  testFaultInvalidatesPendingLifecycleGeneration();
  testInvalidatedContainmentRelatchesWithoutStaleSend();
  testRecoveryRestoreLastCommandRetransmitsWithoutPhysicalAssumption();
  testRetransmitFalseDedupesFromSuccessfulCommandTruth();
  return 0;
}
