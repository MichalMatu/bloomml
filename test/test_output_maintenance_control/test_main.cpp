#include "climate/output/control/OutputMaintenanceControl.h"

#ifdef BLOOMML_TEST_SOCKET_BRIDGE
#include "climate/runtime/admin/SocketMaintenanceBridge.h"
#include <cstring>
#endif

#include <array>
#include <cassert>
#include <cstdint>

namespace {
namespace output = growbox::app::output;

class FakeTransport final : public output::OutputTransport {
public:
  bool admitsCommissioning(output::OutputEndpointId endpoint) const noexcept override {
    return endpoint == commissioning_endpoint;
  }
  output::OutputEndpointId commissioning_endpoint = output::kInvalidOutputEndpoint;
  output::TxResult send(const output::OutputCommand& command) noexcept override {
    ++count;
    last = command;
    return result;
  }
  output::TxResult result{output::TransportStatus::Completed, output::TransportError::None};
  output::OutputCommand last{};
  unsigned count{0U};
};

class FakeAsync final : public output::AsyncMaintenanceTransport {
public:
  bool handles(output::OutputEndpointId endpoint) const noexcept override {
    return enabled && (endpoint == 1U || endpoint == 10U);
  }
  bool admitsCommissioning(output::OutputEndpointId endpoint) const noexcept override {
    return commissioning && (endpoint == 1U || endpoint == 10U);
  }
  bool start(const output::AsyncMaintenanceRequest& request) noexcept override {
    ++starts;
    last = request;
    return accept_start;
  }
  bool poll(const output::AsyncMaintenanceRequest&, std::uint64_t,
            output::AsyncMaintenanceCompletion& completion) noexcept override {
    ++polls;
    if (!ready)
      return false;
    completion = {last, result, relay};
    if (stale)
      ++completion.request.command.sequence;
    return true;
  }
  void cancel(const output::AsyncMaintenanceRequest&) noexcept override {
    ++cancels;
  }
  bool enabled{}, ready{}, stale{}, accept_start{true}, commissioning{};
  unsigned starts{}, polls{}, cancels{};
  output::AsyncMaintenanceRequest last{};
  output::PhysicalOutputState relay = output::PhysicalOutputState::Unknown;
  output::TxResult result{output::TransportStatus::Completed, output::TransportError::None};
};

struct Fixture {
  output::OutputPolicyConfig policy{output::makeSafeDefaultOutputPolicyConfig(1U, 2U, 3U)};
  output::OutputStateStore state{};
  output::BinaryActuatorPolicy fan{};
  output::BinaryActuatorPolicy humidifier{};
  output::OutputSupervisorResolverConfig resolver{};
  output::OutputSupervisorLifecycle lifecycle;
  FakeTransport lifecycle_transport{};
  output::OutputLifecycleExecutor executor;
  output::OutputAutomationControl automation;
  FakeTransport raw_transport{};
  FakeAsync async_transport{};
  output::OutputMaintenanceControl maintenance;

  explicit Fixture(output::OutputStartupMode startup = output::OutputStartupMode::Normal)
      : lifecycle(policy, startup),
        executor(policy, lifecycle, lifecycle_transport, state, configureResolver()),
        automation(lifecycle, executor), maintenance(policy, lifecycle, automation, executor, state,
                                                     resolver, raw_transport, &async_transport) {
    assert(output::validateOutputPolicyConfig(policy) == output::OutputPolicyConfigStatus::Ok);
    assert(state.valid());
    assert(executor.valid());
    assert(automation.valid());
    assert(maintenance.valid());
  }

  output::OutputSupervisorResolverConfig configureResolver() {
    const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{1U, 2U,
                                                                                          3U};
    assert(state.configure(endpoints, 3U));
    resolver.endpoints[0] = {1U, &fan};
    resolver.endpoints[1] = {2U, nullptr};
    resolver.endpoints[2] = {3U, &humidifier};
    resolver.count = 3U;
    return resolver;
  }

  output::ScheduleIntent scheduleOff() const {
    output::ScheduleIntent schedule{};
    schedule.metadata.source = output::OutputSource::Schedule;
    schedule.metadata.reason = output::OutputReason::ScheduleRequest;
    assert(output::setEndpointIntent(schedule.endpoints[0], 2U, 0.0F));
    return schedule;
  }

  void bootstrapAutomatic() {
    const auto begin = lifecycle.apply(output::OutputLifecycleCommand::BeginArming);
    assert(begin.status == output::OutputLifecycleTransitionStatus::Applied);
    assert(executor.start(begin, 0U, scheduleOff()));
    for (std::uint64_t now = 0U; executor.active() && now < 10U; ++now) {
      executor.tick(now);
    }
    assert(!executor.active());
    const auto armed = lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded);
    assert(armed.status == output::OutputLifecycleTransitionStatus::Applied);
    assert(lifecycle.mode() == output::SupervisorMode::Automatic);
  }

  void enterMaintenance(output::SafetyEnvelope safety = {}) {
    assert(maintenance.requestEnter());
    for (std::uint64_t now = 100U;
         now < 120U && lifecycle.mode() != output::SupervisorMode::MaintenanceLocked; ++now) {
      automation.tick(now, scheduleOff(), safety);
      maintenance.tick(now, safety);
    }
    assert(lifecycle.mode() == output::SupervisorMode::MaintenanceLocked);
    assert(!maintenance.transitionActive());
  }
};

void testIsolatedServiceBootNeverArmsOrSendsAutomaticCommands() {
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  assert(f.lifecycle.mode() == output::SupervisorMode::BootLocked);
  assert(!f.automation.requestEnabled(true));
  assert(!f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan,
                                   output::BinaryOutputState::On, 1U));
  assert(f.maintenance.requestEnter());
  auto report = f.maintenance.tick(2U, {});
  assert(report.mode == output::SupervisorMode::MaintenanceLocked);
  assert(f.lifecycle_transport.count == 0U && f.raw_transport.count == 0U);
  assert(!f.automation.requestEnabled(true));
  assert(!f.maintenance.requestExit());
  for (unsigned n = 0; n < 4U; ++n) {
    for (auto state : {output::BinaryOutputState::On, output::BinaryOutputState::Off}) {
      assert(f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan, state, 10U + n));
      report = f.maintenance.tick(10U + n, {});
      assert(report.has_raw_result &&
             report.raw_transport.status == output::TransportStatus::Completed);
      assert(f.raw_transport.last.endpoint == 1U && f.raw_transport.last.state == state);
    }
  }
  assert(f.raw_transport.count == 8U && f.lifecycle_transport.count == 0U);
  assert(f.state.find(1U)->physical.state == output::PhysicalOutputState::Unknown);
  output::SafetyEnvelope safety{};
  assert(output::setSafetyConstraint(safety.endpoints[0], 1U, output::SafetyConstraint::ForceOn,
                                     output::OutputReason::ThermalSafety));
  assert(f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan,
                                  output::BinaryOutputState::Off, 30U));
  assert(f.maintenance.tick(30U, safety).status == output::OutputMaintenanceStatus::SafetyVeto);
  assert(f.raw_transport.count == 8U);
  f.lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(!f.maintenance.requestEnter());
  assert(!f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan,
                                   output::BinaryOutputState::On, 31U));
  assert(!f.automation.requestEnabled(true));
}

void testIdentificationSequence() {
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  assert(!f.maintenance.requestIdentify(Role::ExhaustFan, 0U));
  assert(f.maintenance.requestEnter());
  f.maintenance.tick(1U, {});
  assert(f.maintenance.requestIdentify(Role::ExhaustFan, 10U));
  assert(!f.maintenance.requestIdentify(Role::Humidifier, 10U));
  assert(!f.maintenance.requestRaw(Role::Humidifier, State::On, 10U));
  assert(!f.maintenance.requestExit());
  for (unsigned step = 0; step < 8U; ++step) {
    auto now = 10U + step * 2000U;
    auto r = f.maintenance.tick(now, {});
    assert(r.identify_completed == step + 1U);
    assert(r.identify_active == (step != 7U));
    assert(f.raw_transport.count == step + 1U);
    assert(f.raw_transport.last.endpoint == 1U);
    assert(f.raw_transport.last.state == (step % 2U == 0U ? State::On : State::Off));
    f.maintenance.tick(now + 1999U, {});
    assert(f.raw_transport.count == step + 1U);
  }
  assert(f.lifecycle_transport.count == 0U);
  assert(f.state.find(1U)->physical.state == output::PhysicalOutputState::Unknown);
  assert(f.maintenance.requestIdentify(Role::ExhaustFan, 17000U));
  output::SafetyEnvelope safety{};
  assert(output::setSafetyConstraint(safety.endpoints[0], 1U, output::SafetyConstraint::ForceOn,
                                     output::OutputReason::ThermalSafety));
  auto r = f.maintenance.tick(17000U, safety);
  assert(!r.identify_active && r.identify_completed == 0U);
  assert(r.status == output::OutputMaintenanceStatus::SafetyVeto && f.raw_transport.count == 8U);
  assert(f.maintenance.requestIdentify(Role::Humidifier, 18000U));
  f.raw_transport.result = {output::TransportStatus::Failed, output::TransportError::IoFailure};
  r = f.maintenance.tick(18000U, {});
  assert(!r.identify_active && r.status == output::OutputMaintenanceStatus::TxFailed);
  f.maintenance.tick(24000U, {});
  assert(f.raw_transport.count == 9U);
}

void testAsyncMaintenanceBoundary() {
  using Mode = output::OutputStartupMode;
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Status = output::OutputMaintenanceStatus;
  Fixture f(Mode::MaintenanceOnly);
  f.async_transport.enabled = true;
  f.enterMaintenance();
  assert(f.maintenance.requestIdentify(Role::ExhaustFan, 200U));
  auto r = f.maintenance.tick(200U, {});
  assert(r.raw_pending && r.identify_completed == 0U && !r.has_raw_result);
  assert(f.async_transport.starts == 1U && f.raw_transport.count == 0U);
  assert(!f.state.find(1U)->has_successful_command);
  assert(!f.maintenance.requestRaw(Role::Humidifier, State::On, 201U));
  r = f.maintenance.tick(201U, {});
  assert(r.raw_pending && f.async_transport.polls == 1U && r.identify_completed == 0U);
  f.async_transport.ready = true;
  f.async_transport.relay = output::PhysicalOutputState::On;
  r = f.maintenance.tick(300U, {});
  assert(!r.raw_pending && r.identify_completed == 1U && r.has_raw_result);
  assert(r.reported_relay == output::PhysicalOutputState::On);
  assert(r.physical == output::PhysicalOutputState::Unknown);
  assert(f.state.find(1U)->last_successful_ms == 300U);
  assert(f.state.find(1U)->physical.state == output::PhysicalOutputState::Unknown);
  f.maintenance.tick(2299U, {});
  assert(f.async_transport.starts == 1U);
  f.maintenance.tick(2300U, {});
  assert(f.async_transport.starts == 2U);
  f.async_transport.stale = true;
  r = f.maintenance.tick(2301U, {});
  assert(r.status == Status::FaultLocked && !r.raw_pending && !r.identify_active);
  assert(f.async_transport.cancels == 1U && f.raw_transport.count == 0U);

  for (unsigned fault = 0; fault < 5U; ++fault) {
    Fixture g(Mode::MaintenanceOnly);
    g.async_transport.enabled = true;
    g.enterMaintenance();
    assert(g.maintenance.requestRaw(Role::ExhaustFan, State::On, 200U));
    g.maintenance.tick(200U, {});
    output::SafetyEnvelope safety{};
    if (fault == 0U)
      assert(output::setSafetyConstraint(safety.endpoints[0], 1U,
                                         output::SafetyConstraint::ForceOff,
                                         output::OutputReason::ThermalSafety));
    if (fault == 1U)
      g.lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
    if (fault == 3U) {
      g.async_transport.ready = true;
      g.async_transport.result = {output::TransportStatus::Failed,
                                  output::TransportError::IoFailure};
    }
    if (fault == 4U) {
      g.async_transport.ready = true;
      g.async_transport.relay = output::PhysicalOutputState::Off;
    }
    r = g.maintenance.tick(fault == 2U ? 5200U : 201U, safety);
    assert(r.status == Status::FaultLocked && !r.raw_pending);
    assert(g.async_transport.cancels == 1U && g.raw_transport.count == 0U);
    assert(g.async_transport.polls == (fault >= 3U ? 1U : 0U));
    assert(r.reported_relay == output::PhysicalOutputState::Unknown);
    assert(!g.state.find(1U)->has_successful_command);
    assert(!g.maintenance.requestRaw(Role::ExhaustFan, State::On, 6000U));
  }
}

void testUnassignedCommissioning() {
  using Mode = output::OutputStartupMode;
  using State = output::BinaryOutputState;
  using Status = output::OutputMaintenanceStatus;
  Fixture f(Mode::MaintenanceOnly);
  f.async_transport.enabled = true;
  f.async_transport.commissioning = true;
  assert(!f.maintenance.requestCommissioningRaw(10U, State::On, 1U));
  f.enterMaintenance();
  assert(!f.maintenance.requestRawEndpoint(10U, State::On, 200U));
  assert(!f.maintenance.requestCommissioningRaw(1U, State::On, 200U));
  assert(!f.maintenance.requestCommissioningRaw(11U, State::On, 200U));
  assert(f.maintenance.requestCommissioningRaw(10U, State::On, 200U));
  assert(f.maintenance.tick(200U, {}).raw_pending);
  assert(!f.maintenance.requestCommissioningRaw(10U, State::Off, 201U));
  f.async_transport.ready = true;
  f.async_transport.relay = output::PhysicalOutputState::On;
  const auto r = f.maintenance.tick(201U, {});
  assert(r.status == Status::Ready && r.has_raw_result && !r.raw_pending);
  assert(r.raw_command.endpoint == 10U && r.reported_relay == output::PhysicalOutputState::On);
  assert(r.physical == output::PhysicalOutputState::Unknown);
  assert(f.state.find(10U) == nullptr && !f.state.find(1U)->has_successful_command);
  assert(f.raw_transport.count == 0U && f.async_transport.starts == 1U);
  assert(!f.maintenance.requestExit());

  Fixture normal;
  normal.bootstrapAutomatic();
  normal.enterMaintenance();
  normal.async_transport.enabled = true;
  normal.async_transport.commissioning = true;
  assert(!normal.maintenance.requestCommissioningRaw(10U, State::On, 200U));

  for (bool reserved : {false, true}) {
    Fixture g(Mode::MaintenanceOnly);
    g.async_transport.enabled = true;
    g.async_transport.commissioning = true;
    g.enterMaintenance();
    assert(g.maintenance.requestCommissioningRaw(10U, State::On, 200U));
    if (reserved)
      g.maintenance.tick(200U, {});
    g.async_transport.commissioning = false;
    assert(g.maintenance.tick(201U, {}).status == Status::FaultLocked);
    assert(g.async_transport.cancels == (reserved ? 1U : 0U));
    assert(g.async_transport.polls == 0U && g.raw_transport.count == 0U);
  }
}

void testUnassignedRfCommissioning() {
  using Mode = output::OutputStartupMode;
  using State = output::BinaryOutputState;
  using Status = output::OutputMaintenanceStatus;
  Fixture f(Mode::MaintenanceOnly);
  f.enterMaintenance();
  assert(!f.maintenance.requestCommissioningRaw(11U, State::On, 200U));
  f.raw_transport.commissioning_endpoint = 11U;
  assert(f.maintenance.requestCommissioningRaw(11U, State::On, 200U));
  const auto result = f.maintenance.tick(200U, {});
  assert(result.status == Status::Ready && result.has_raw_result && !result.raw_pending);
  assert(result.physical == output::PhysicalOutputState::Unknown);
  assert(result.reported_relay == output::PhysicalOutputState::Unknown);
  assert(f.raw_transport.count == 1U && f.raw_transport.last.endpoint == 11U);
  assert(f.state.find(11U) == nullptr && !f.state.find(1U)->has_successful_command);
  assert(f.maintenance.requestCommissioningRaw(11U, State::Off, 201U));
  f.raw_transport.commissioning_endpoint = output::kInvalidOutputEndpoint;
  assert(f.maintenance.tick(201U, {}).status == Status::FaultLocked);
  assert(f.raw_transport.count == 1U);

  Fixture collision(Mode::MaintenanceOnly);
  collision.enterMaintenance();
  collision.raw_transport.commissioning_endpoint = 10U;
  collision.async_transport.enabled = true;
  collision.async_transport.commissioning = true;
  assert(!collision.maintenance.requestCommissioningRaw(10U, State::On, 200U));
  collision.async_transport.enabled = false;
  assert(collision.maintenance.requestCommissioningRaw(10U, State::On, 201U));
  collision.async_transport.enabled = true;
  assert(collision.maintenance.tick(201U, {}).status == Status::FaultLocked);
  assert(collision.raw_transport.count == 0U && collision.async_transport.starts == 0U);

  Fixture failed(Mode::MaintenanceOnly);
  failed.enterMaintenance();
  failed.raw_transport.commissioning_endpoint = 11U;
  failed.raw_transport.result = {output::TransportStatus::Failed,
                                 output::TransportError::IoFailure};
  assert(failed.maintenance.requestCommissioningRaw(11U, State::On, 200U));
  const auto failure = failed.maintenance.tick(200U, {});
  assert(failure.status == Status::FaultLocked && failure.has_raw_result);
  assert(failed.raw_transport.count == 1U);
  assert(!failed.maintenance.requestCommissioningRaw(11U, State::Off, 201U));
}

#ifdef BLOOMML_TEST_SOCKET_BRIDGE
void testSocketReadOnlyBoot() {
  namespace admin = growbox::app::climate_io::runtime::admin;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  admin::SocketApi api;
  admin::SocketMaintenanceBridge bridge(api, f.maintenance);
  std::array<char, admin::SocketApi::kResponseBytes> json{};
  assert(f.maintenance.mode() == output::SupervisorMode::BootLocked);
  assert(bridge.probeIdle() && !bridge.idle());
  assert(api.add(10U, "shelly", admin::SocketTransport::Shelly));
  bridge.refreshReadiness(1U, [](auto, auto) { return true; });
  api.projectReadOnlyShellyRelays([](auto) { return output::PhysicalOutputState::Off; });
  assert(api.handle("GET", {}, json.data(), json.size()) == admin::SocketApiResult::Ok);
  assert(std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(std::strstr(json.data(), "\"switch_ready\":false"));
  assert(api.handle("POST", R"({"id":"shelly","action":"set","state":"on"})", json.data(),
                    json.size()) == admin::SocketApiResult::NotReady);
  bridge.beforeTick(100U);
  bridge.afterTick();
  assert(f.maintenance.mode() == output::SupervisorMode::BootLocked);
  assert(f.raw_transport.count == 0U);
  assert(f.maintenance.requestEnter());
  assert(!bridge.probeIdle());
}

void testSocketMaintenanceBridge() {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Result = admin::SocketApiResult;
  using Physical = output::PhysicalOutputState;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  f.enterMaintenance();
  f.async_transport.enabled = true;
  f.async_transport.commissioning = true;
  f.raw_transport.commissioning_endpoint = 2U;
  admin::SocketApi api;
  admin::SocketMaintenanceBridge bridge(api, f.maintenance);
  std::array<char, admin::SocketApi::kResponseBytes> json{};
  auto post = [&](std::string_view body) {
    return api.handle("POST", body, json.data(), json.size());
  };
  auto tick = [&](std::uint64_t now) {
    bridge.beforeTick(now);
    f.maintenance.tick(now, {});
    bridge.afterTick();
    assert(api.handle("GET", {}, json.data(), json.size()) == Result::Ok);
  };
  assert(api.add(10U, "shelly", admin::SocketTransport::Shelly));
  assert(api.add(2U, "rf", admin::SocketTransport::Rf433));
  assert(api.add(1U, "wrong", admin::SocketTransport::Rf433));
  assert(api.setReady(10U, true) && api.setReady(2U, true) && api.setReady(1U, true));
  assert(post(R"({"id":"wrong","action":"set","state":"on"})") == Result::Accepted);
  tick(190U);
  assert(f.async_transport.starts == 0U && f.raw_transport.count == 0U);
  assert(post(R"({"id":"rf","action":"set","state":"on"})") == Result::Accepted);
  tick(200U);
  assert(f.raw_transport.count == 1U);
  assert(std::strstr(json.data(), "\"signal\":\"sent\""));
  assert(post(R"({"id":"shelly","action":"set","state":"on"})") == Result::Accepted);
  tick(201U);
  assert(f.async_transport.starts == 1U);
  f.async_transport.ready = true;
  f.async_transport.relay = Physical::On;
  tick(202U);
  assert(std::strstr(json.data(), "\"reported_state\":\"on\""));
  assert(post(R"({"id":"shelly","action":"set","state":"off"})") == Result::Accepted);
  tick(203U);
  assert(api.setReady(10U, false) && api.setReady(10U, true));
  f.async_transport.relay = Physical::Off;
  tick(204U);
  assert(f.async_transport.cancels == 1U);
  assert(f.maintenance.mode() == output::SupervisorMode::FaultLocked);
  assert(!std::strstr(json.data(), "\"reported_state\":\"off\""));
  assert(!std::strstr(json.data(), "\"switch_ready\":true"));
  assert(post(R"({"id":"rf","action":"set","state":"off"})") == Result::NotReady);
}

void testSocketHttpOwnerCycle() {
  namespace admin = growbox::app::climate_io::runtime::admin;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  f.enterMaintenance();
  f.async_transport.enabled = true;
  f.async_transport.commissioning = true;
  admin::SocketApi api;
  admin::SocketHttpMailbox http;
  admin::SocketMaintenanceBridge bridge(api, f.maintenance);
  assert(api.add(10U, "shelly", admin::SocketTransport::Shelly));
  const auto ready = [](auto, auto) { return true; };
  constexpr auto set = R"({"id":"shelly","action":"set","state":"on"})";
  assert(http.submit(true, set, 1U, 100U, 200U));
  unsigned reads = 0U;
  const auto replacement = [&]() { return ++reads == 1U ? 1U : 2U; };
  bridge.serviceBeforeTick(http, 101U, replacement, ready);
  f.maintenance.tick(101U, {});
  bridge.serviceAfterTick(replacement, ready);
  assert(f.async_transport.starts == 0U);
  std::array<char, admin::SocketApi::kResponseBytes> json{};
  admin::SocketApiResult result{};
  assert(http.collect(2U, 102U, json.data(), json.size(), result) ==
         admin::SocketHttpResult::Rejected);
  assert(http.submit(true, set, 2U, 103U, 200U));
  const auto current = [] { return 2U; };
  bridge.serviceBeforeTick(http, 104U, current, ready);
  f.maintenance.tick(104U, {});
  bridge.serviceAfterTick(current, ready);
  assert(f.async_transport.starts == 1U);
  const auto closed = [] { return 0U; };
  bridge.serviceBeforeTick(http, 105U, closed, ready);
  f.maintenance.tick(105U, {});
  bridge.serviceAfterTick(closed, ready);
  assert(f.async_transport.cancels == 1U && f.async_transport.polls == 0U);
}

void testSocketReadinessProjection() {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Result = admin::SocketApiResult;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  f.enterMaintenance();
  f.async_transport.enabled = true;
  f.async_transport.commissioning = true;
  admin::SocketApi api;
  admin::SocketMaintenanceBridge bridge(api, f.maintenance);
  assert(api.add(10U, "shelly", admin::SocketTransport::Shelly));
  assert(api.add(1U, "wrong", admin::SocketTransport::Rf433));
  std::array<char, admin::SocketApi::kResponseBytes> json{};
  const auto ready = [](auto, auto) { return true; };
  const auto not_ready = [](auto, auto) { return false; };
  auto post = [&](std::string_view id) { return api.handle("POST", id, json.data(), json.size()); };
  constexpr auto set = R"({"id":"shelly","action":"set","state":"on"})";
  bridge.refreshReadiness(0U, ready);
  assert(post(set) == Result::NotReady);
  bridge.refreshReadiness(1U, not_ready);
  assert(post(set) == Result::NotReady);
  bridge.refreshReadiness(1U, ready);
  assert(post(R"({"id":"wrong","action":"set","state":"on"})") == Result::NotReady);
  assert(post(set) == Result::Accepted);
  // A new login must revoke even when there was no observed closed window.
  bridge.refreshReadiness(2U, ready);
  bridge.beforeTick(99U);
  f.maintenance.tick(99U, {});
  bridge.afterTick();
  assert(f.async_transport.starts == 0U);
  assert(post(set) == Result::Accepted);
  bridge.beforeTick(100U);
  f.maintenance.tick(100U, {});
  bridge.afterTick();
  bridge.refreshReadiness(3U, ready);
  bridge.beforeTick(101U);
  f.maintenance.tick(101U, {});
  bridge.afterTick();
  assert(f.async_transport.cancels == 1U && f.async_transport.polls == 0U);
  assert(post(set) == Result::NotReady);
}
#endif

void testExactRawCancellation() {
  using Mode = output::OutputStartupMode;
  using State = output::BinaryOutputState;
  using Status = output::OutputMaintenanceStatus;
  for (bool reserved : {false, true}) {
    Fixture f(Mode::MaintenanceOnly);
    f.async_transport.enabled = true;
    f.enterMaintenance();
    assert(f.maintenance.requestRawEndpoint(1U, State::On, 200U));
    const auto sequence = f.maintenance.report().raw_command.sequence;
    if (reserved)
      f.maintenance.tick(200U, {});
    assert(!f.maintenance.cancelRawRequest(sequence + 1U));
    assert(f.maintenance.cancelRawRequest(sequence));
    assert(!f.maintenance.cancelRawRequest(sequence));
    auto report = f.maintenance.tick(201U, {});
    assert(report.status == Status::FaultLocked && !report.raw_pending);
    assert(report.reported_relay == output::PhysicalOutputState::Unknown);
    assert(f.async_transport.cancels == (reserved ? 1U : 0U));
    assert(f.async_transport.polls == 0U && f.raw_transport.count == 0U);
    assert(!f.maintenance.requestRawEndpoint(1U, State::Off, 202U));
  }
}

void testRawDeniedOutsideMaintenance() {
  Fixture f;
  f.bootstrapAutomatic();
  assert(!f.maintenance.requestRaw(output::OutputEndpointRole::ScheduledLight,
                                   output::BinaryOutputState::On, 10U));
  assert(f.raw_transport.count == 0U);
}

void testSafeEntryCompletesBeforeMaintenanceAndClearsPhysicalTruth() {
  Fixture f;
  f.bootstrapAutomatic();
  assert(f.state.recordPhysicalObservation(2U, output::PhysicalOutputState::On, 50U, 1U));
  const unsigned before = f.lifecycle_transport.count;
  assert(f.maintenance.requestEnter());
  f.automation.tick(100U, f.scheduleOff(), {});
  auto report = f.maintenance.tick(100U, {});
  assert(report.mode == output::SupervisorMode::Disabled);
  assert(report.enter_pending);
  assert(f.lifecycle.mode() != output::SupervisorMode::MaintenanceLocked);
  for (std::uint64_t now = 101U;
       now < 120U && f.lifecycle.mode() != output::SupervisorMode::MaintenanceLocked; ++now) {
    f.automation.tick(now, f.scheduleOff(), {});
    report = f.maintenance.tick(now, {});
  }
  assert(f.lifecycle.mode() == output::SupervisorMode::MaintenanceLocked);
  assert(f.lifecycle_transport.count >= before + 3U);
  const auto* lamp = f.state.find(2U);
  assert(lamp != nullptr);
  assert(!lamp->physical.has_independent_feedback);
  assert(lamp->physical.state == output::PhysicalOutputState::Unknown);
}

void testHardSafetyVetoAndAlignedRawCommand() {
  Fixture f;
  f.bootstrapAutomatic();
  f.enterMaintenance();

  output::SafetyEnvelope safety{};
  assert(output::setSafetyConstraint(safety.endpoints[0], 1U, output::SafetyConstraint::ForceOn,
                                     output::OutputReason::ThermalSafety));
  assert(f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan,
                                  output::BinaryOutputState::Off, 200U));
  auto report = f.maintenance.tick(200U, safety);
  assert(report.status == output::OutputMaintenanceStatus::SafetyVeto);
  assert(f.raw_transport.count == 0U);

  assert(f.maintenance.requestRaw(output::OutputEndpointRole::ExhaustFan,
                                  output::BinaryOutputState::On, 201U));
  report = f.maintenance.tick(201U, safety);
  assert(report.status == output::OutputMaintenanceStatus::Ready);
  assert(report.has_raw_result);
  assert(f.raw_transport.count == 1U);
  assert(f.raw_transport.last.source == output::OutputSource::Maintenance);
  assert(f.raw_transport.last.reason == output::OutputReason::MaintenanceRequest);
  assert(f.fan.known() && f.fan.on());
  const auto* fan = f.state.find(1U);
  assert(fan != nullptr && fan->has_successful_command);
  assert(fan->last_successful_command.source == output::OutputSource::Maintenance);
  assert(fan->physical.state == output::PhysicalOutputState::Unknown);
}

void testFailedRawDoesNotAdvanceBinaryPolicy() {
  Fixture f;
  f.bootstrapAutomatic();
  f.enterMaintenance();
  assert(!f.humidifier.known() || !f.humidifier.on());
  f.raw_transport.result = {output::TransportStatus::Failed, output::TransportError::IoFailure};
  assert(f.maintenance.requestRaw(output::OutputEndpointRole::Humidifier,
                                  output::BinaryOutputState::On, 300U));
  const auto report = f.maintenance.tick(300U, {});
  assert(report.status == output::OutputMaintenanceStatus::TxFailed);
  assert(!f.humidifier.on());
  const auto* humidifier = f.state.find(3U);
  assert(humidifier != nullptr && humidifier->has_attempt);
  assert(humidifier->last_transport.status == output::TransportStatus::Failed);
  assert(!humidifier->has_successful_command ||
         humidifier->last_successful_command.state != output::BinaryOutputState::On);
}

void testExitRearmsThroughDisabledAndArming() {
  Fixture f;
  f.bootstrapAutomatic();
  f.enterMaintenance();
  assert(f.maintenance.requestExit());
  auto report = f.maintenance.tick(400U, {});
  assert(report.mode == output::SupervisorMode::Disabled);
  assert(report.rearm_pending);
  assert(f.automation.requestedEnabled());

  auto automation_report = f.automation.tick(401U, f.scheduleOff(), {});
  report = f.maintenance.tick(401U, {});
  assert(automation_report.mode == output::SupervisorMode::Arming);
  assert(report.rearm_pending);

  automation_report = f.automation.tick(402U, f.scheduleOff(), {});
  report = f.maintenance.tick(402U, {});
  assert(automation_report.mode == output::SupervisorMode::Automatic);
  assert(report.mode == output::SupervisorMode::Automatic);
  assert(!report.rearm_pending);
  assert(report.status == output::OutputMaintenanceStatus::Ready);
}

void testEntryFailureFaultLocks() {
  Fixture f;
  f.bootstrapAutomatic();
  f.lifecycle_transport.result = {output::TransportStatus::Failed,
                                  output::TransportError::IoFailure};
  assert(f.maintenance.requestEnter());
  output::OutputMaintenanceReport report{};
  for (std::uint64_t now = 500U;
       now < 540U && f.lifecycle.mode() != output::SupervisorMode::FaultLocked; ++now) {
    f.automation.tick(now, f.scheduleOff(), {});
    report = f.maintenance.tick(now, {});
  }
  assert(f.lifecycle.mode() == output::SupervisorMode::FaultLocked);
  report = f.maintenance.tick(540U, {});
  assert(report.status == output::OutputMaintenanceStatus::FaultLocked);
  assert(f.raw_transport.count == 0U);
}

void testPhysicalEndpointIdentification() {
  using State = output::BinaryOutputState;
  Fixture f(output::OutputStartupMode::MaintenanceOnly);
  assert(!f.maintenance.requestRawEndpoint(1U, State::On, 1U));
  f.enterMaintenance();
  assert(!f.maintenance.requestRawEndpoint(99U, State::On, 200U));
  assert(!f.maintenance.requestIdentifyEndpoint(99U, 200U));
  assert(f.maintenance.requestRawEndpoint(3U, State::On, 200U));
  assert(f.maintenance.tick(200U, {}).has_raw_result);
  assert(f.raw_transport.last.endpoint == 3U);
  assert(f.raw_transport.last.state == State::On);
  assert(f.maintenance.report().physical == output::PhysicalOutputState::Unknown);
  assert(f.maintenance.requestRawEndpoint(3U, State::Off, 201U));
  assert(f.maintenance.tick(201U, {}).has_raw_result);
  assert(f.raw_transport.last.state == State::Off);
  assert(f.maintenance.requestIdentifyEndpoint(1U, 202U));
  assert(!f.maintenance.requestRawEndpoint(3U, State::On, 202U));
  assert(f.maintenance.tick(202U, {}).identify_active);
}

} // namespace

int main() {
  testPhysicalEndpointIdentification();
  testIsolatedServiceBootNeverArmsOrSendsAutomaticCommands();
  testIdentificationSequence();
  testAsyncMaintenanceBoundary();
  testExactRawCancellation();
  testUnassignedCommissioning();
  testUnassignedRfCommissioning();
#ifdef BLOOMML_TEST_SOCKET_BRIDGE
  testSocketReadOnlyBoot();
  testSocketMaintenanceBridge();
  testSocketReadinessProjection();
  testSocketHttpOwnerCycle();
#endif
  testRawDeniedOutsideMaintenance();
  testSafeEntryCompletesBeforeMaintenanceAndClearsPhysicalTruth();
  testHardSafetyVetoAndAlignedRawCommand();
  testFailedRawDoesNotAdvanceBinaryPolicy();
  testExitRearmsThroughDisabledAndArming();
  testEntryFailureFaultLocks();
  return 0;
}
