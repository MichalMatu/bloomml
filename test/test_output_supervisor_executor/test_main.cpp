#include "climate/output/supervisor/OutputSupervisorExecutor.h"
#include "climate/runtime/network/ShellyCommissioningTransport.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

namespace output = growbox::app::output;
constexpr output::OutputEndpointId kFan = 1U;
constexpr output::OutputEndpointId kLamp = 2U;
constexpr output::OutputEndpointId kHumidifier = 3U;

class FakeTransport final : public output::OutputTransport {
public:
  std::array<output::TxResult, output::kOutputEndpointCapacity> scripted{};
  std::array<output::OutputCommand, output::kOutputEndpointCapacity> sent{};
  std::size_t scripted_count{0U};
  std::size_t sent_count{0U};

  output::TxResult send(const output::OutputCommand& command) noexcept override {
    assert(sent_count < sent.size());
    sent[sent_count] = command;
    const auto result =
        sent_count < scripted_count
            ? scripted[sent_count]
            : output::TxResult{output::TransportStatus::Completed, output::TransportError::None};
    ++sent_count;
    return result;
  }
};

output::OutputStateStore makeStore() {
  output::OutputStateStore store;
  const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{
      kFan, kLamp, kHumidifier};
  assert(store.configure(endpoints, 3U));
  return store;
}

output::OutputSupervisorResolverConfig makeConfig(output::BinaryActuatorPolicy& fan,
                                                  output::BinaryActuatorPolicy& humidifier) {
  output::OutputSupervisorResolverConfig config{};
  config.endpoints[0] = {kFan, &fan};
  config.endpoints[1] = {kLamp, nullptr};
  config.endpoints[2] = {kHumidifier, &humidifier};
  config.count = 3U;
  return config;
}

void setIntent(output::EndpointIntent& intent, output::OutputEndpointId endpoint, float level) {
  assert(output::setEndpointIntent(intent, endpoint, level));
}

output::OutputSupervisorCycleInput allOnInput(std::uint64_t now_ms) {
  output::OutputSupervisorCycleInput input{};
  input.monotonic_ms = now_ms;
  input.control.metadata.sequence = 11U;
  input.control.metadata.reason = output::OutputReason::ClimateDecision;
  setIntent(input.control.endpoints[0], kFan, 1.0F);
  setIntent(input.control.endpoints[1], kHumidifier, 1.0F);
  input.schedule.metadata.sequence = 12U;
  input.schedule.metadata.reason = output::OutputReason::ScheduleRequest;
  setIntent(input.schedule.endpoints[0], kLamp, 1.0F);
  return input;
}

void assertPhysicalUnknown(const output::OutputStateStore& store,
                           output::OutputEndpointId endpoint) {
  const auto* state = store.find(endpoint);
  assert(state != nullptr);
  assert(state->physical.state == output::PhysicalOutputState::Unknown);
  assert(!state->physical.has_independent_feedback);
}

void runPartialFailureAt(std::size_t failure_index) {
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport transport;
  transport.scripted_count = 3U;
  for (std::size_t i = 0U; i < 3U; ++i) {
    transport.scripted[i] = {output::TransportStatus::Completed, output::TransportError::None};
  }
  transport.scripted[failure_index] = {output::TransportStatus::Failed,
                                       output::TransportError::IoFailure};
  output::OutputSupervisorExecutor executor(transport, store, config);
  assert(executor.valid());

  output::OutputSupervisorResolution resolution{};
  assert(resolver.resolve(allOnInput(1'000U), store, resolution));
  assert(resolution.plan.size == 3U);
  assert(resolution.plan.steps[0].endpoint == kFan);
  assert(resolution.plan.steps[1].endpoint == kLamp);
  assert(resolution.plan.steps[2].endpoint == kHumidifier);

  output::ExecutionReport report{};
  assert(executor.execute(resolution, 1'005U, report));
  assert(transport.sent_count == 3U);
  assert(report.size == 3U);
  for (std::size_t i = 0U; i < 3U; ++i) {
    assert(report.steps[i].command.endpoint == resolution.plan.steps[i].endpoint);
    assert(report.steps[i].physical == output::PhysicalOutputState::Unknown);
    const auto expected_status =
        i == failure_index ? output::TransportStatus::Failed : output::TransportStatus::Completed;
    assert(report.steps[i].transport.status == expected_status);
    const auto* state = store.find(resolution.plan.steps[i].endpoint);
    assert(state != nullptr);
    assert(state->has_resolved);
    assert(state->has_attempt);
    assert(state->last_attempt_ms == 1'005U);
    assert(state->last_transport.status == expected_status);
    assert(state->has_successful_command == (i != failure_index));
    assertPhysicalUnknown(store, resolution.plan.steps[i].endpoint);
  }

  if (failure_index == 0U) {
    assert(!fan.known());
  } else {
    assert(fan.known() && fan.on());
  }
  if (failure_index == 2U) {
    assert(!humidifier.known());
  } else {
    assert(humidifier.known() && humidifier.on());
  }
}

void testFirstMiddleLastFailureRemainExplicitAndDoNotStopPlan() {
  runPartialFailureAt(0U);
  runPartialFailureAt(1U);
  runPartialFailureAt(2U);
}

void testFailedPolicyCommandDoesNotAdvanceAndCanRetry() {
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport transport;
  transport.scripted_count = 2U;
  transport.scripted[0] = {output::TransportStatus::Failed, output::TransportError::IoFailure};
  transport.scripted[1] = {output::TransportStatus::Completed, output::TransportError::None};
  output::OutputSupervisorExecutor executor(transport, store, config);

  output::OutputSupervisorCycleInput input{};
  input.monotonic_ms = 2'000U;
  input.control.metadata.sequence = 20U;
  setIntent(input.control.endpoints[0], kFan, 1.0F);

  output::OutputSupervisorResolution first{};
  assert(resolver.resolve(input, store, first));
  assert(first.plan.size == 1U);
  const auto generation_before = fan.generation();
  output::ExecutionReport report{};
  assert(executor.execute(first, 2'001U, report));
  assert(report.steps[0].transport.status == output::TransportStatus::Failed);
  assert(!fan.known());
  assert(fan.generation() == generation_before + 1U);

  input.monotonic_ms = 2'100U;
  output::OutputSupervisorResolution retry{};
  assert(resolver.resolve(input, store, retry));
  assert(retry.plan.size == 1U);
  assert(executor.execute(retry, 2'101U, report));
  assert(report.steps[0].transport.status == output::TransportStatus::Completed);
  assert(fan.known() && fan.on());
  assert(fan.generation() == generation_before + 2U);
}

void testSuccessfulCommandsDeduplicateOnNextResolution() {
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport transport;
  output::OutputSupervisorExecutor executor(transport, store, config);

  auto input = allOnInput(3'000U);
  output::OutputSupervisorResolution first{};
  assert(resolver.resolve(input, store, first));
  assert(first.plan.size == 3U);
  output::ExecutionReport report{};
  assert(executor.execute(first, 3'001U, report));
  assert(transport.sent_count == 3U);

  input.monotonic_ms = 3'100U;
  output::OutputSupervisorResolution repeated{};
  assert(resolver.resolve(input, store, repeated));
  assert(repeated.plan.size == 0U);
  assert(executor.execute(repeated, 3'101U, report));
  assert(report.size == 0U);
  assert(transport.sent_count == 3U);
}

void testStalePolicyProposalFailsBeforeTransport() {
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport transport;
  output::OutputSupervisorExecutor executor(transport, store, config);

  output::OutputSupervisorCycleInput input{};
  input.monotonic_ms = 4'000U;
  setIntent(input.control.endpoints[0], kFan, 1.0F);
  output::OutputSupervisorResolution resolution{};
  assert(resolver.resolve(input, store, resolution));
  assert(resolution.plan.size == 1U);

  fan.synchronize(output::BinaryOutputState::Off, 4'001U);
  output::ExecutionReport report{};
  assert(!executor.execute(resolution, 4'002U, report));
  assert(report.size == 0U);
  assert(transport.sent_count == 0U);
}

void testTransportNeverOverwritesIndependentPhysicalFeedback() {
  output::BinaryActuatorPolicy fan;
  output::BinaryActuatorPolicy humidifier;
  auto store = makeStore();
  assert(store.recordPhysicalObservation(kLamp, output::PhysicalOutputState::On, 5'000U, 91U));
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport transport;
  output::OutputSupervisorExecutor executor(transport, store, config);

  output::OutputSupervisorCycleInput input{};
  input.monotonic_ms = 5'100U;
  input.schedule.metadata.sequence = 92U;
  setIntent(input.schedule.endpoints[0], kLamp, 0.0F);
  output::OutputSupervisorResolution resolution{};
  assert(resolver.resolve(input, store, resolution));
  assert(resolution.plan.size == 1U);

  output::ExecutionReport report{};
  assert(executor.execute(resolution, 5'101U, report));
  assert(report.size == 1U);
  assert(report.steps[0].physical == output::PhysicalOutputState::Unknown);
  const auto* lamp = store.find(kLamp);
  assert(lamp != nullptr);
  assert(lamp->has_successful_command);
  assert(lamp->last_successful_command.state == output::BinaryOutputState::Off);
  assert(lamp->physical.has_independent_feedback);
  assert(lamp->physical.state == output::PhysicalOutputState::On);
  assert(lamp->physical.observed_ms == 5'000U);
  assert(lamp->physical.sequence == 91U);
}

class FakeAsync final : public output::AsyncMaintenanceTransport {
public:
  bool handles(output::OutputEndpointId endpoint) const noexcept override {
    return endpoint == kFan || endpoint == kHumidifier;
  }
  bool admitsSupervisor(output::OutputEndpointId endpoint) const noexcept override {
    return admitted && handles(endpoint);
  }
  bool readOnlyBusy() const noexcept override {
    return reading;
  }
  bool start(const output::AsyncMaintenanceRequest& request) noexcept override {
    assert(!active && !reading);
    ++starts;
    pending = request;
    active = true;
    return true;
  }
  bool poll(const output::AsyncMaintenanceRequest& request, std::uint64_t,
            output::AsyncMaintenanceCompletion& reply) noexcept override {
    assert(active && output::sameAsyncRequest(pending, request));
    ++polls;
    if (!ready)
      return false;
    reply = {pending,
             {output::TransportStatus::Completed, output::TransportError::None},
             pending.command.state == output::BinaryOutputState::On
                 ? output::PhysicalOutputState::On
                 : output::PhysicalOutputState::Off};
    if (wrong_reply)
      ++reply.request.command.sequence;
    active = false;
    ready = false;
    return true;
  }
  void cancel(const output::AsyncMaintenanceRequest&) noexcept override {
    ++cancels;
    active = false;
  }
  output::AsyncMaintenanceRequest pending{};
  unsigned starts{}, polls{}, cancels{};
  bool active{}, ready{}, wrong_reply{}, admitted{true}, reading{};
};

void testMixedAsyncExecutionAndModeFence() {
  using Status = output::AsyncSupervisorStatus;
  output::BinaryActuatorPolicy fan, humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport rf;
  FakeAsync shelly;
  output::OutputSupervisorExecutor executor(rf, store, config, &shelly);
  output::AsyncSupervisorContext live{};
  live.configuration_generation = 1U;
  live.lifecycle_generation = 2U;
  live.mode = output::SupervisorMode::Automatic;
  live.endpoints[0] = {kFan, 1U, true};
  live.endpoints[1] = {kHumidifier, 1U, true};
  output::OutputSupervisorResolution resolution{};
  output::ExecutionReport sync{};
  output::AsyncSupervisorEvent event{};
  auto cycle = [&](std::uint64_t now) {
    assert(resolver.resolve(allOnInput(now), store, resolution));
    assert(executor.executeMixed(resolution, now, live, sync, event));
  };
  assert(resolver.resolve(allOnInput(100U), store, resolution));
  assert(!executor.execute(resolution, 100U, sync)); // no synchronous fallback
  assert(rf.sent_count == 0U);
  cycle(100U);
  assert(event.status == Status::Pending && event.command.endpoint == kFan);
  assert(executor.asyncPending() && shelly.starts == 1U && shelly.polls == 0U);
  assert(sync.size == 1U && rf.sent_count == 1U && rf.sent[0].endpoint == kLamp);
  assert(!fan.known() && !store.find(kFan)->has_successful_command);
  cycle(200U);
  assert(event.status == Status::Pending && shelly.starts == 1U && shelly.polls == 1U);
  shelly.ready = true;
  cycle(300U);
  assert(event.status == Status::Completed &&
         event.reported_relay == output::PhysicalOutputState::On);
  assert(!executor.asyncPending() && fan.known() && fan.on() && fan.lastChangeMs() == 300U);
  assert(store.find(kFan)->last_successful_ms == 300U);
  assertPhysicalUnknown(store, kFan);
  cycle(400U);
  assert(event.status == Status::Pending && event.command.endpoint == kHumidifier);
  assert(shelly.starts == 2U && rf.sent_count == 1U);
  // A mode change for another endpoint must not revoke this reservation.
  ++live.endpoints[0].revision;
  cycle(500U);
  assert(event.status == Status::Pending && shelly.polls == 3U);
  ++live.endpoints[1].revision;
  cycle(600U);
  assert(event.status == Status::CancelledUncertain && shelly.cancels == 1U);
  assert(executor.asyncFaulted() && !executor.asyncPending());
  assert(!store.find(kHumidifier)->has_successful_command);
  cycle(700U);
  assert(event.status == Status::NotAdmitted && event.command.endpoint == kHumidifier &&
         shelly.starts == 2U);
  assert(executor.quarantined(kHumidifier) && !executor.quarantined(kFan));
  assert(store.find(kFan)->has_successful_command && fan.on());
  auto peer_off = allOnInput(121000U);
  setIntent(peer_off.control.endpoints[0], kFan, 0.0F);
  assert(resolver.resolve(peer_off, store, resolution));
  assert(executor.executeMixed(resolution, 121000U, live, sync, event));
  assert(event.status == Status::Pending && event.command.endpoint == kFan);
  shelly.ready = true;
  peer_off.monotonic_ms = 121100U;
  assert(resolver.resolve(peer_off, store, resolution));
  assert(executor.executeMixed(resolution, 121100U, live, sync, event));
  assert(event.status == Status::Completed && event.command.endpoint == kFan && !fan.on());
  assert(executor.quarantined(kHumidifier) && !store.find(kHumidifier)->has_successful_command);
}

void testAsyncVetoAndInvalidReply() {
  using Status = output::AsyncSupervisorStatus;
  for (unsigned kind = 0U; kind < 5U; ++kind) {
    output::BinaryActuatorPolicy fan, humidifier;
    auto store = makeStore();
    const auto config = makeConfig(fan, humidifier);
    output::OutputSupervisorResolver resolver(config);
    FakeTransport rf;
    FakeAsync shelly;
    output::OutputSupervisorExecutor executor(rf, store, config, &shelly);
    output::AsyncSupervisorContext live{};
    live.configuration_generation = 1U;
    live.lifecycle_generation = 1U;
    live.mode = output::SupervisorMode::Automatic;
    live.endpoints[0] = {kFan, 1U, true};
    live.endpoints[1] = {kHumidifier, 1U, true};
    output::OutputSupervisorResolution resolution{};
    output::ExecutionReport sync{};
    output::AsyncSupervisorEvent event{};
    assert(resolver.resolve(allOnInput(100U), store, resolution));
    assert(executor.executeMixed(resolution, 100U, live, sync, event));
    assert(event.status == Status::Pending);
    auto next = allOnInput(kind == 4U ? 5100U : 200U);
    if (kind == 0U)
      assert(output::setSafetyConstraint(next.safety.endpoints[0], kFan,
                                         output::SafetyConstraint::ForceOff,
                                         output::OutputReason::ThermalSafety));
    if (kind == 1U)
      ++live.configuration_generation;
    if (kind == 2U)
      ++live.lifecycle_generation;
    if (kind == 3U) {
      shelly.ready = true;
      shelly.wrong_reply = true;
    }
    assert(resolver.resolve(next, store, resolution));
    assert(executor.executeMixed(resolution, next.monotonic_ms, live, sync, event));
    assert(event.status == Status::CancelledUncertain && executor.asyncFaulted());
    assert(!fan.known() && !store.find(kFan)->has_successful_command);
    assert(shelly.polls == (kind == 3U ? 1U : 0U));
    assert(shelly.cancels == 1U && shelly.starts == 1U);
  }
}

class ScriptedShellyPort final : public output::ShellyRpcPort {
public:
  bool idle() const noexcept override {
    return !busy;
  }
  bool dispatch(const output::ShellyRpcRequest& req, std::uint64_t) noexcept override {
    assert(!busy);
    busy = true;
    last = req;
    if (req.method == output::ShellyRpcMethod::Set) {
      ++writes;
      relay = req.on;
    }
    return true;
  }
  bool receive(output::ShellyRpcResponse& response) noexcept override {
    if (!busy)
      return false;
    busy = false;
    response = {last.token, last.method, true, last.target, {last.target, true, relay, true, 0.0F}};
    return true;
  }
  void cancel() noexcept override {
    busy = false;
    ++cancels;
  }
  output::ShellyRpcRequest last{};
  bool busy{}, relay{};
  unsigned writes{}, cancels{};
};

void testRealShellyAdapterThroughSupervisor() {
  namespace rt = growbox::app::climate_io::runtime;
  using Status = output::AsyncSupervisorStatus;
  output::BinaryActuatorPolicy fan, humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport rf;
  ScriptedShellyPort port;
  rt::ShellyCommissioningConfig shelly{};
  shelly.targets.count = 1U;
  shelly.targets.locations[0] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 3, 0, true}};
  shelly.endpoints[0] = kFan;
  assert(shelly.valid());
  output::ShellyMaintenanceAdapter maintenance(shelly.bindings(), 1U, port);
  assert(maintenance.admitsCommissioning(kFan) && !maintenance.admitsSupervisor(kFan));
  output::ShellyMaintenanceAdapter adapter(shelly.bindings(), 1U, port,
                                           output::ShellyExecutionScope::Supervisor);
  assert(!adapter.admitsCommissioning(kFan) && adapter.admitsSupervisor(kFan));
  rt::ShellyCommissioningProbe probe(shelly, port);
  rt::ShellyCommissioningTransport transport(adapter, probe);
  output::OutputSupervisorExecutor executor(rf, store, config, &transport);
  output::AsyncSupervisorContext live{};
  live.configuration_generation = 1U;
  live.lifecycle_generation = 2U;
  live.mode = output::SupervisorMode::Automatic;
  live.endpoints[0] = {kFan, 1U, false};
  const rt::WifiReadiness wifi{true, 1U};
  output::OutputSupervisorResolution resolution{};
  output::ExecutionReport sync{};
  output::AsyncSupervisorEvent event{};
  auto cycle = [&](std::uint64_t now, bool on) {
    auto input = allOnInput(now);
    setIntent(input.control.endpoints[0], kFan, on ? 1.0F : 0.0F);
    transport.observe(now, wifi);
    assert(resolver.resolve(input, store, resolution));
    assert(executor.executeMixed(resolution, now, live, sync, event));
  };
  cycle(100U, true);
  assert(event.status == Status::NotAdmitted && port.writes == 0U);
  assert(probe.start(kFan, 101U, wifi));
  transport.observe(102U, wifi);
  transport.observe(103U, wifi);
  live.endpoints[0].admitted = true; // verified startup grant
  cycle(104U, true);
  assert(event.status == Status::Pending && port.writes == 0U);
  for (std::uint64_t i = 1U; i <= 8U; ++i) {
    cycle(104U + i * 100U, true);
    assert(event.status == (i == 8U ? Status::Completed : Status::Pending));
    if (i < 8U)
      assert(!store.find(kFan)->has_successful_command);
  }
  assert(port.writes == 1U && port.relay && fan.on());
  assert(event.reported_relay == output::PhysicalOutputState::On);
  assertPhysicalUnknown(store, kFan);
  // The admitted station is unchanged. The transaction itself verifies
  // pinned device identity and status before writing; no redundant probe.
  cycle(121004U, false);
  assert(event.status == Status::Pending && port.writes == 1U);
  for (std::uint64_t i = 1U; i <= 8U; ++i) {
    cycle(121004U + i * 100U, false);
    assert(event.status == (i == 8U ? Status::Completed : Status::Pending));
  }
  assert(port.writes == 2U && !port.relay && fan.known() && !fan.on());
  assert(event.reported_relay == output::PhysicalOutputState::Off);
  assert(rf.sent_count == 2U); // lamp and humidifier still synchronous
  assertPhysicalUnknown(store, kFan);
}

void testReadOnlyReservationDefersWithoutWrite() {
  using Status = output::AsyncSupervisorStatus;
  output::BinaryActuatorPolicy fan, humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport rf;
  FakeAsync shelly;
  output::OutputSupervisorExecutor executor(rf, store, config, &shelly);
  output::AsyncSupervisorContext live{};
  live.configuration_generation = 1U;
  live.lifecycle_generation = 2U;
  live.mode = output::SupervisorMode::Automatic;
  live.endpoints[0] = {kFan, 1U, false, true};
  live.endpoints[1] = {kHumidifier, 1U, true};
  output::OutputSupervisorResolution resolution{};
  output::ExecutionReport sync{};
  output::AsyncSupervisorEvent event{};
  const auto cycle = [&](std::uint64_t now) {
    assert(resolver.resolve(allOnInput(now), store, resolution));
    assert(executor.executeMixed(resolution, now, live, sync, event));
  };
  shelly.reading = true;
  cycle(100U);
  assert(event.status == Status::DeferredReadOnly && shelly.starts == 0U);
  assert(!executor.asyncPending() && !store.find(kFan)->has_attempt);
  cycle(15100U);
  assert(event.status == Status::DeferredReadOnly && shelly.starts == 0U);
  live.endpoints[0].read_only_wait = false;
  cycle(15200U);
  assert(event.status == Status::DeferredReadOnly && shelly.starts == 0U);
  shelly.reading = false;
  live.endpoints[0].admitted = true;
  cycle(15300U);
  assert(event.status == Status::Pending && shelly.starts == 1U);
  ++live.endpoints[0].revision;
  cycle(15400U);
  assert(event.status == Status::CancelledUncertain && shelly.cancels == 1U);
}

void testQualifiedUnavailableOnDefersWithoutBlockingPeerOff() {
  using Status = output::AsyncSupervisorStatus;
  output::BinaryActuatorPolicy fan, humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport rf;
  FakeAsync shelly;
  output::OutputSupervisorExecutor executor(rf, store, config, &shelly);
  for (const auto endpoint : {kFan, kHumidifier}) {
    output::OutputCommand cmd{};
    cmd.endpoint = endpoint;
    cmd.state = endpoint == kFan ? output::BinaryOutputState::Off : output::BinaryOutputState::On;
    cmd.source = output::OutputSource::Climate;
    cmd.reason = output::OutputReason::ClimateDecision;
    cmd.sequence = 1U;
    cmd.due_ms = 100U;
    assert(store.recordAttempt(cmd, 100U,
                               {output::TransportStatus::Completed, output::TransportError::None}));
    (endpoint == kFan ? fan : humidifier).synchronize(cmd.state, 100U);
  }
  output::AsyncSupervisorContext live{};
  live.configuration_generation = 1U;
  live.lifecycle_generation = 2U;
  live.mode = output::SupervisorMode::Automatic;
  live.endpoints[0] = {kFan, 1U, false, true};
  live.endpoints[1] = {kHumidifier, 1U, true};
  output::OutputSupervisorResolution resolution{};
  output::ExecutionReport sync{};
  output::AsyncSupervisorEvent event{};
  const auto cycle = [&](std::uint64_t now, bool hard_safety = false, bool manual = true,
                         bool peer_on = false) {
    auto input = allOnInput(now);
    input.schedule = {};
    if (manual) {
      input.manual.metadata.sequence = 20U;
      input.manual.metadata.reason = output::OutputReason::ManualRequest;
      setIntent(input.manual.endpoints[0], kFan, 1.0F);
    }
    setIntent(input.control.endpoints[1], kHumidifier, peer_on ? 1.0F : 0.0F);
    if (hard_safety)
      assert(output::setSafetyConstraint(input.safety.endpoints[0], kFan,
                                         output::SafetyConstraint::ForceOn,
                                         output::OutputReason::ThermalSafety));
    assert(resolver.resolve(input, store, resolution));
    assert(executor.executeMixed(resolution, now, live, sync, event));
  };
  cycle(130000U);
  assert(event.status == Status::Pending && event.command.endpoint == kHumidifier);
  assert(shelly.starts == 1U && !executor.asyncFaulted());
  assert(store.find(kFan)->last_attempt_ms == 100U && fan.known() && !fan.on());
  shelly.ready = true;
  cycle(130100U);
  assert(event.status == Status::Completed && event.command.endpoint == kHumidifier);
  cycle(130200U);
  assert(event.status == Status::NotAdmitted && event.command.endpoint == kFan);
  cycle(160200U);
  assert(event.status == Status::NotAdmitted && shelly.starts == 1U);
  assert(!executor.asyncPending() && !executor.asyncFaulted());
  assertPhysicalUnknown(store, kFan);
  cycle(160300U, true);
  assert(event.status == Status::NotAdmitted && shelly.starts == 1U);
  live.endpoints[0].read_only_wait = false;
  cycle(160400U);
  assert(event.status == Status::NotAdmitted && shelly.starts == 1U);
  live.endpoints[0].read_only_wait = true;
  cycle(260400U, false, false); // Climate may contain mandatory safety demand.
  assert(event.status == Status::NotAdmitted && shelly.starts == 1U);
  cycle(260500U, false, true, true); // Independent admitted peer ON.
  assert(event.status == Status::Pending && event.command.endpoint == kHumidifier);
  shelly.ready = true;
  cycle(260550U, false, true, true);
  assert(event.status == Status::Completed && event.command.endpoint == kHumidifier);
  live.endpoints[0].admitted = true;
  cycle(260600U, false, true, true);
  assert(event.status == Status::Pending && event.command.endpoint == kFan);
  shelly.ready = true;
  cycle(260700U, false, true, true);
  assert(event.status == Status::Completed && fan.on() && shelly.starts == 3U);
}

void testSafetyOnlyNonAutomaticAndUncertainChannelIsolation() {
  using Status = output::AsyncSupervisorStatus;
  output::BinaryActuatorPolicy fan, humidifier;
  auto store = makeStore();
  const auto config = makeConfig(fan, humidifier);
  output::OutputSupervisorResolver resolver(config);
  FakeTransport rf;
  FakeAsync shelly;
  output::OutputSupervisorExecutor executor(rf, store, config, &shelly);
  output::AsyncSupervisorContext live{};
  live.configuration_generation = 1U;
  live.lifecycle_generation = 2U;
  live.mode = output::SupervisorMode::Arming;
  live.safety_only = true;
  live.endpoints[0] = {kFan, 1U, true};
  live.endpoints[1] = {kHumidifier, 1U, true};
  output::OutputSupervisorResolution resolution{};
  output::ExecutionReport sync{};
  output::AsyncSupervisorEvent event{};
  const auto cycle = [&](std::uint64_t now) {
    auto input = allOnInput(now);
    input.mode = live.mode;
    assert(output::setSafetyConstraint(input.safety.endpoints[0], kFan,
                                       output::SafetyConstraint::ForceOff,
                                       output::OutputReason::ThermalSafety));
    assert(output::setSafetyConstraint(input.safety.endpoints[1], kHumidifier,
                                       output::SafetyConstraint::ForceOff,
                                       output::OutputReason::FaultContainment));
    assert(resolver.resolve(input, store, resolution));
    assert(executor.executeMixed(resolution, now, live, sync, event));
  };
  cycle(100U);
  assert(event.status == Status::Pending && event.command.endpoint == kFan &&
         event.command.source == output::OutputSource::Safety && rf.sent_count == 0U);
  assert(executor.safetyPending());
  ++live.lifecycle_generation;
  cycle(200U);
  assert(event.status == Status::CancelledUncertain && shelly.cancels == 1U);
  assert(executor.asyncFaulted() && !store.find(kFan)->has_successful_command);
  live.mode = output::SupervisorMode::FaultLocked;
  cycle(300U);
  assert(event.status == Status::Pending && event.command.endpoint == kHumidifier);
  shelly.ready = true;
  cycle(400U);
  assert(event.status == Status::Completed && event.command.endpoint == kHumidifier);
  cycle(500U);
  assert(event.status == Status::FaultLocked && shelly.starts == 2U);
  assert(executor.asyncFaulted() && !store.find(kFan)->has_successful_command);
  assert(store.find(kHumidifier)->has_successful_command && rf.sent_count == 0U);
}

} // namespace

int main() {
  testSafetyOnlyNonAutomaticAndUncertainChannelIsolation();
  testReadOnlyReservationDefersWithoutWrite();
  testQualifiedUnavailableOnDefersWithoutBlockingPeerOff();
  testFirstMiddleLastFailureRemainExplicitAndDoNotStopPlan();
  testFailedPolicyCommandDoesNotAdvanceAndCanRetry();
  testSuccessfulCommandsDeduplicateOnNextResolution();
  testStalePolicyProposalFailsBeforeTransport();
  testTransportNeverOverwritesIndependentPhysicalFeedback();
  testMixedAsyncExecutionAndModeFence();
  testAsyncVetoAndInvalidReply();
  testRealShellyAdapterThroughSupervisor();
  return 0;
}
