#include "climate/output/LampSafety.h"
#include "climate/output/control/OutputManualControl.h"
#include "climate/output/supervisor/OutputSupervisorResolver.h"
#include "climate/runtime/admin/OwnerOutputMailbox.h"
#include "climate/runtime/core/RuntimeOutputAdmission.h"

#include <cassert>

namespace {
namespace output = growbox::app::output;

output::OutputPolicyConfig policy() {
  return output::makeSafeDefaultOutputPolicyConfig(1U, 2U, 3U);
}

output::OutputSupervisorLifecycle automaticLifecycle(const output::OutputPolicyConfig& config) {
  output::OutputSupervisorLifecycle lifecycle(config);
  assert(lifecycle.valid());
  assert(lifecycle.apply(output::OutputLifecycleCommand::BeginArming).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.mode() == output::SupervisorMode::Automatic);
  return lifecycle;
}

void testRoleMappingAndConsumeOnce() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  assert(control.valid());

  const auto report = control.request(output::OutputEndpointRole::ScheduledLight,
                                      output::BinaryOutputState::On, 1234U);
  assert(report.status == output::OutputManualRequestStatus::Accepted);
  assert(report.endpoint == 2U);
  assert(report.sequence != 0U);
  assert(control.pending());

  output::ManualIntent intent{};
  assert(control.consume(intent));
  assert(!control.pending());
  assert(intent.metadata.source == output::OutputSource::Manual);
  assert(intent.metadata.reason == output::OutputReason::ManualRequest);
  assert(intent.metadata.monotonic_ms == 1234U);
  assert(intent.metadata.sequence == report.sequence);
  assert(output::endpointIntentActive(intent.endpoints[0]));
  assert(intent.endpoints[0].endpoint == 2U);
  assert(intent.endpoints[0].level == 1.0F);

  assert(!control.consume(intent));
  assert(!output::endpointIntentActive(intent.endpoints[0]));
}

void testBusyDoesNotReplacePendingCommand() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  const auto first =
      control.request(output::OutputEndpointRole::ExhaustFan, output::BinaryOutputState::On, 10U);
  assert(first.status == output::OutputManualRequestStatus::Accepted);
  const auto second =
      control.request(output::OutputEndpointRole::Humidifier, output::BinaryOutputState::Off, 20U);
  assert(second.status == output::OutputManualRequestStatus::Busy);

  output::ManualIntent intent{};
  assert(control.consume(intent));
  assert(intent.endpoints[0].endpoint == 1U);
  assert(intent.endpoints[0].level == 1.0F);
}

void testNonAutomaticModesDenyRequests() {
  const auto config = policy();
  output::OutputSupervisorLifecycle lifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  assert(control.valid());
  auto report = control.request(output::OutputEndpointRole::ScheduledLight,
                                output::BinaryOutputState::On, 1U);
  assert(report.status == output::OutputManualRequestStatus::ModeDenied);
  assert(!control.pending());

  assert(lifecycle.apply(output::OutputLifecycleCommand::BeginArming).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  report = control.request(output::OutputEndpointRole::ScheduledLight,
                           output::BinaryOutputState::On, 2U);
  assert(report.status == output::OutputManualRequestStatus::ModeDenied);

  assert(lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  report = control.request(output::OutputEndpointRole::ScheduledLight,
                           output::BinaryOutputState::On, 3U);
  assert(report.status == output::OutputManualRequestStatus::ModeDenied);
}

void testInvalidConfigurationFailsClosed() {
  output::OutputPolicyConfig invalid{};
  output::OutputSupervisorLifecycle lifecycle(invalid);
  output::OutputManualControl control(invalid, lifecycle);
  assert(!control.valid());
  const auto report =
      control.request(output::OutputEndpointRole::ExhaustFan, output::BinaryOutputState::On, 0U);
  assert(report.status == output::OutputManualRequestStatus::InvalidConfiguration);
}

void testSequenceAdvancesAcrossConsumedRequests() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  const auto first =
      control.request(output::OutputEndpointRole::Humidifier, output::BinaryOutputState::On, 1U);
  output::ManualIntent intent{};
  assert(control.consume(intent));
  const auto second =
      control.request(output::OutputEndpointRole::Humidifier, output::BinaryOutputState::Off, 2U);
  assert(second.status == output::OutputManualRequestStatus::Accepted);
  assert(second.sequence > first.sequence);
  assert(control.consume(intent));
  assert(intent.endpoints[0].endpoint == 3U);
  assert(intent.endpoints[0].level == 0.0F);
}

void testHeldModesAreIndependentAndExplicitlyReleased() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Status = output::OutputManualRequestStatus;
  assert(control.requestHeld(Role::ExhaustFan, State::On, 1U).status == Status::Accepted);
  assert(control.requestHeld(Role::Humidifier, State::Off, 2U).status == Status::Accepted);
  assert(control.held(Role::ExhaustFan) && control.held(Role::Humidifier));
  assert(!control.held(Role::ScheduledLight));
  output::ManualIntent intent{};
  for (int i = 0; i < 3; ++i) {
    assert(control.consume(intent));
    assert(intent.endpoints[0].endpoint == 1U && intent.endpoints[0].level == 1.0F);
    assert(intent.endpoints[1].endpoint == 3U && intent.endpoints[1].level == 0.0F);
    assert(!output::endpointIntentActive(intent.endpoints[2]));
  }
  assert(control.request(Role::ExhaustFan, State::Off, 3U).status == Status::Busy);
  assert(control.returnToAuto(Role::ExhaustFan));
  assert(!control.held(Role::ExhaustFan) && control.held(Role::Humidifier));
  assert(control.consume(intent));
  assert(intent.endpoints[0].endpoint == 3U);
  assert(!output::endpointIntentActive(intent.endpoints[1]));
  assert(control.returnToAuto(Role::Humidifier));
  assert(!control.consume(intent));
}

void testHeldAndPendingCannotSurviveLifecycleGeneration() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Status = output::OutputManualRequestStatus;
  using Command = output::OutputLifecycleCommand;
  assert(control.requestHeld(Role::ExhaustFan, State::On, 1U).status == Status::Accepted);
  assert(control.request(Role::ScheduledLight, State::On, 2U).status == Status::Accepted);
  lifecycle.apply(Command::EnterFault);
  assert(!control.held(Role::ExhaustFan) && !control.pending());
  // Even if no cycle consumed the old state during the fault, it cannot replay.
  lifecycle.apply(Command::BeginRecovery);
  lifecycle.apply(Command::RecoverySucceeded);
  output::ManualIntent intent{};
  assert(!control.consume(intent));
  assert(control.requestHeld(Role::Humidifier, State::Off, 3U).status == Status::Accepted);
  assert(control.consume(intent));
  assert(intent.endpoints[0].endpoint == 3U && intent.endpoints[0].level == 0.0F);
}

void testAutoReleaseAndHeldRequestDiscardSupersededOneShot() {
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Status = output::OutputManualRequestStatus;
  assert(control.request(Role::ScheduledLight, State::On, 1U).status == Status::Accepted);
  assert(control.requestHeld(Role::ScheduledLight, State::Off, 2U).status == Status::Accepted);
  output::ManualIntent intent{};
  assert(control.consume(intent));
  assert(intent.endpoints[0].endpoint == 2U && intent.endpoints[0].level == 0.0F);
  assert(control.returnToAuto(Role::ScheduledLight));
  assert(control.request(Role::ExhaustFan, State::On, 3U).status == Status::Accepted);
  assert(control.returnToAuto(Role::ExhaustFan));
  assert(!control.consume(intent));
}

// New integration scenario: use the real manual owner, lifecycle, resolver,
// binary dwell policy and thermal envelope. No transport is instantiated.
void testHeldManualSafetyAndAutoArbitration() {
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Source = output::OutputSource;
  using Status = output::OutputManualRequestStatus;
  namespace thermal = growbox::app::climate_io::stage28d;
  auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl manual(config, lifecycle);
  output::OutputStateStore store;
  assert(store.configure({1U, 2U, 3U}, 3U));
  output::BinaryActuatorPolicyConfig dwell{};
  dwell.min_on_ms = 1000U;
  dwell.min_off_ms = 1000U;
  output::BinaryActuatorPolicy fan(dwell), humidifier(dwell);
  output::OutputSupervisorResolverConfig mapping{};
  mapping.count = 3U;
  mapping.endpoints[0] = {1U, &fan};
  mapping.endpoints[1] = {2U, nullptr};
  mapping.endpoints[2] = {3U, &humidifier};
  output::OutputSupervisorResolver resolver(mapping);
  output::OutputSupervisorCycleInput cycle{};
  cycle.mode = lifecycle.mode();
  cycle.monotonic_ms = 1000U;
  assert(output::setEndpointIntent(cycle.control.endpoints[0], 1U, 0.0F));
  assert(output::setEndpointIntent(cycle.control.endpoints[1], 3U, 1.0F));
  assert(output::setEndpointIntent(cycle.schedule.endpoints[0], 2U, 0.0F));
  assert(manual.requestHeld(Role::ExhaustFan, State::On, 1000U).status == Status::Accepted);
  assert(manual.requestHeld(Role::ScheduledLight, State::On, 1000U).status == Status::Accepted);
  assert(manual.consume(cycle.manual));
  output::OutputSupervisorResolution result{};
  assert(resolver.resolve(cycle, store, result));
  assert(result.endpoints[0].source == Source::Manual);
  assert(result.endpoints[0].resolved_state == State::On);
  assert(result.endpoints[1].source == Source::Manual);
  assert(result.endpoints[1].resolved_state == State::On);
  assert(result.endpoints[2].source == Source::Climate);
  assert(fan.commit(result.endpoints[0].policy_proposal, true));
  assert(manual.requestHeld(Role::ExhaustFan, State::Off, 1100U).status == Status::Accepted);
  cycle.monotonic_ms = 1100U;
  assert(manual.consume(cycle.manual));
  assert(resolver.resolve(cycle, store, result));
  assert(result.endpoints[0].source == Source::Manual);
  assert(result.endpoints[0].held_by_dwell);
  // The resolver reports the proposed target even while dwell suppresses
  // execution. Actual command state remains ON; no fan command is queued.
  assert(result.endpoints[0].resolved_state == State::Off);
  assert(fan.known() && fan.state() == State::On);
  assert(!result.endpoints[0].policy_proposal.command_required);
  for (std::size_t i = 0U; i < result.plan.size; ++i)
    assert(result.plan.steps[i].endpoint != 1U);
  // Actual independent thermal safety applies even while timer is OFF and
  // manual requests lamp ON and fan OFF. Missing temperature forces the
  // same conservative protection.
  thermal::LampSafetyController safety;
  thermal::LampSafetyInput input{};
  input.scheduled_light_level = 0.0F;
  input.exhaust_fan_available = true;
  input.monotonic_ms = 1100U;
  thermal::LampSafetyEnvelopeSnapshot envelope{};
  assert(thermal::buildLampSafetyEnvelope(input, safety.evaluate(input), 10U, 2U, 1U, envelope));
  cycle.safety = envelope.envelope;
  assert(resolver.resolve(cycle, store, result));
  assert(result.endpoints[0].source == Source::Safety &&
         result.endpoints[0].resolved_state == State::On);
  assert(result.endpoints[1].source == Source::Safety &&
         result.endpoints[1].resolved_state == State::Off);
  assert(result.endpoints[2].source == Source::Climate);
  // Explicit AUTO releases only the specified endpoint, not the other held mode.
  assert(manual.returnToAuto(Role::ScheduledLight));
  assert(manual.consume(cycle.manual));
  cycle.safety = {};
  cycle.monotonic_ms = 2500U;
  assert(resolver.resolve(cycle, store, result));
  assert(result.endpoints[0].source == Source::Manual &&
         result.endpoints[0].resolved_state == State::Off);
  assert(result.endpoints[1].source == Source::Schedule &&
         result.endpoints[1].resolved_state == State::Off);
  assert(manual.returnToAuto(Role::ExhaustFan));
  assert(!manual.consume(cycle.manual));
  assert(resolver.resolve(cycle, store, result));
  assert(result.endpoints[0].source == Source::Climate);
  // Do not admit ordinary manual action in a fault or replay after recovery.
  assert(manual.requestHeld(Role::ScheduledLight, State::On, 2600U).status == Status::Accepted);
  lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(manual.requestHeld(Role::ScheduledLight, State::On, 2700U).status == Status::ModeDenied);
  lifecycle.apply(output::OutputLifecycleCommand::BeginRecovery);
  lifecycle.apply(output::OutputLifecycleCommand::RecoverySucceeded);
  assert(!manual.consume(cycle.manual));
}

void testOwnerCommandContextAndReplay() {
  using Status = output::OwnerOutputStatus;
  using Action = output::OwnerOutputAction;
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  output::OwnerOutputContext live{11U, 22U, 33U, 1000U, true};
  auto fan = control.ownerMode(Role::ExhaustFan);
  assert(fan.valid && !fan.manual && fan.endpoint == 1U);
  output::OwnerOutputCommand on{11U,
                                22U,
                                33U,
                                fan.lifecycle_generation,
                                fan.revision,
                                2000U,
                                Role::ExhaustFan,
                                1U,
                                Action::ManualOn};
  auto bad = on;
  bad.endpoint = 2U;
  assert(control.applyOwnerCommand(bad, live).status == Status::BindingMismatch);
  bad = on;
  bad.role = static_cast<Role>(255U);
  assert(control.applyOwnerCommand(bad, live).status == Status::BindingMismatch);
  bad = on;
  bad.action = static_cast<Action>(255U);
  assert(control.applyOwnerCommand(bad, live).status == Status::InvalidAction);
  bad = on;
  bad.deadline_ms = live.now_ms;
  assert(control.applyOwnerCommand(bad, live).status == Status::Expired);
  bad.deadline_ms = live.now_ms + 5001U;
  assert(control.applyOwnerCommand(bad, live).status == Status::Expired);
  bad = on;
  ++bad.boot_id;
  assert(control.applyOwnerCommand(bad, live).status == Status::StaleContext);
  bad = on;
  ++bad.configuration_generation;
  assert(control.applyOwnerCommand(bad, live).status == Status::StaleContext);
  bad = on;
  ++bad.session_epoch;
  assert(control.applyOwnerCommand(bad, live).status == Status::StaleContext);
  auto denied = live;
  denied.output_admitted = false;
  assert(control.applyOwnerCommand(on, denied).status == Status::NotAdmitted);
  denied = live;
  denied.session_epoch = 0U;
  assert(control.applyOwnerCommand(on, denied).status == Status::NotAdmitted);
  output::ManualIntent intent{};
  assert(!control.consume(intent));
  assert(control.ownerMode(Role::ExhaustFan).revision == fan.revision);
  const auto accepted = control.applyOwnerCommand(on, live);
  assert(accepted.status == Status::Accepted && accepted.mode.manual);
  assert(accepted.mode.requested == State::On && accepted.mode.revision > fan.revision);
  assert(control.endpointMode(1U).manual && control.endpointMode(1U).requested == State::On);
  assert(!control.endpointMode(3U).manual);
  assert(!control.endpointMode(999U).valid);
  assert(control.consume(intent) && intent.endpoints[0].endpoint == 1U);
  assert(control.applyOwnerCommand(on, live).status == Status::StaleRevision);
  auto release = on;
  release.action = Action::Auto;
  release.expected_revision = accepted.mode.revision;
  const auto released = control.applyOwnerCommand(release, live);
  assert(released.status == Status::Accepted && !released.mode.manual);
  assert(released.mode.revision > accepted.mode.revision);
  assert(!control.consume(intent));
  assert(control.applyOwnerCommand(on, live).status == Status::StaleRevision);
  auto old = on;
  old.expected_revision = released.mode.revision;
  lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(control.applyOwnerCommand(old, live).status == Status::StaleContext);
  old.lifecycle_generation = lifecycle.generation();
  assert(control.applyOwnerCommand(old, live).status == Status::ModeDenied);
  lifecycle.apply(output::OutputLifecycleCommand::BeginRecovery);
  lifecycle.apply(output::OutputLifecycleCommand::RecoverySucceeded);
  assert(control.applyOwnerCommand(old, live).status == Status::StaleContext);
  assert(!control.consume(intent));
}

void testAdmittedOwnerMailbox() {
  namespace admin = growbox::app::climate_io::runtime::admin;
  using Status = output::OwnerOutputStatus;
  using Action = output::OwnerOutputAction;
  using Role = output::OutputEndpointRole;
  using Collect = admin::OwnerOutputCollect;
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  admin::SessionAdmissionMailbox sessions;
  admin::OwnerOutputMailbox mailbox;
  const auto mode = control.ownerMode(Role::ExhaustFan);
  output::OwnerOutputCommand command{11U,
                                     22U,
                                     33U,
                                     mode.lifecycle_generation,
                                     mode.revision,
                                     2000U,
                                     Role::ExhaustFan,
                                     1U,
                                     Action::ManualOn};
  output::OwnerOutputContext live{11U, 22U, 999U, 1000U, true};
  output::OwnerOutputResult result{};
  output::ManualIntent intent{};
  assert(!mailbox.submit(command, sessions, 44U, 1000U));
  sessions.publish({33U, 44U, 3000U});
  assert(!mailbox.submit(command, sessions, 45U, 1000U));
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(!mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.collect(sessions, 44U, 1000U, result) == Collect::Pending);
  assert(!control.consume(intent));
  assert(mailbox.cancelQueued());
  assert(!mailbox.service(control, sessions, 44U, live));
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  sessions.publish({});
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 1000U, result) == Collect::Rejected);
  assert(!control.consume(intent));
  sessions.publish({33U, 44U, 3000U});
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.service(control, sessions, 45U, live));
  assert(mailbox.collect(sessions, 44U, 1000U, result) == Collect::Rejected);
  assert(!control.consume(intent));
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  live.now_ms = 2000U;
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 2000U, result) == Collect::Rejected);
  assert(!control.consume(intent));
  live.now_ms = 1000U;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  live.output_admitted = false;
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::NotAdmitted && !control.consume(intent));
  live.output_admitted = true;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.service(control, sessions, 44U, live));
  assert(!mailbox.cancelQueued());
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::Accepted && result.mode.manual);
  assert(control.consume(intent) && intent.endpoints[0].endpoint == 1U);
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::StaleRevision);
  command.expected_revision = control.ownerMode(Role::ExhaustFan).revision;
  command.action = Action::Auto;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  sessions.publish({34U, 44U, 3000U});
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Rejected);
  assert(control.held(Role::ExhaustFan));
  command.session_epoch = 34U;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.service(control, sessions, 44U, live));
  sessions.publish({});
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Rejected);
  assert(!control.consume(intent)); // Accepted AUTO survives lost response.
  sessions.publish({35U, 44U, 3000U});
  command.session_epoch = 35U;
  command.expected_revision = control.ownerMode(Role::ExhaustFan).revision;
  command.action = Action::ManualOn;
  // Stale telemetry may deny ON, but must not prevent a bound held OFF intent.
  const auto off_only = [](auto endpoint, auto action) {
    return endpoint == 1U && action == Action::ManualOff;
  };
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.serviceQualified(control, sessions, 44U, live, off_only));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::NotAdmitted && !control.consume(intent));
  command.action = Action::ManualOff;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  assert(mailbox.serviceQualified(control, sessions, 44U, live, off_only));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::Accepted && result.mode.manual &&
         result.mode.requested == output::BinaryOutputState::Off);
  assert(control.consume(intent) && intent.endpoints[0].endpoint == 1U &&
         intent.endpoints[0].level == 0.0F);
  command.expected_revision = control.ownerMode(Role::ExhaustFan).revision;
  command.action = Action::ManualOn;
  assert(mailbox.submit(command, sessions, 44U, 1000U));
  lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(mailbox.service(control, sessions, 44U, live));
  assert(mailbox.collect(sessions, 44U, 1001U, result) == Collect::Ready);
  assert(result.status == Status::StaleContext && !control.consume(intent));
}

void testPerEndpointRevision() {
  using Role = output::OutputEndpointRole;
  using State = output::BinaryOutputState;
  using Status = output::OutputManualRequestStatus;
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl control(config, lifecycle);
  const auto before = control.ownerMode(Role::ExhaustFan).revision;
  assert(control.requestHeld(Role::Humidifier, State::On, 1U).status == Status::Accepted);
  assert(control.ownerMode(Role::ExhaustFan).revision == before);
  const auto humidifier = control.ownerMode(Role::Humidifier).revision;
  assert(control.requestHeld(Role::ExhaustFan, State::Off, 2U).status == Status::Accepted);
  assert(control.ownerMode(Role::ExhaustFan).revision != before);
  assert(control.ownerMode(Role::Humidifier).revision == humidifier);
  assert(control.returnToAuto(Role::ExhaustFan));
  assert(control.ownerMode(Role::Humidifier).revision == humidifier);
}

void testRuntimeOwnerAdmissionContext() {
  namespace rt = growbox::app::climate_io::runtime;
  class Port final : public output::AsyncMaintenanceTransport {
  public:
    bool fresh{true};
    bool handles(output::OutputEndpointId endpoint) const noexcept override {
      return endpoint == 1U || endpoint == 3U;
    }
    bool admitsSupervisor(output::OutputEndpointId endpoint) const noexcept override {
      return handles(endpoint);
    }
    bool admitsLifecycle(output::OutputEndpointId endpoint) const noexcept override {
      return handles(endpoint);
    }
    bool hasFreshEvidence(output::OutputEndpointId, std::uint64_t) const noexcept override {
      return fresh;
    }
    bool start(const output::AsyncMaintenanceRequest&) noexcept override {
      assert(false);
      return false;
    }
    bool poll(const output::AsyncMaintenanceRequest&, std::uint64_t,
              output::AsyncMaintenanceCompletion&) noexcept override {
      assert(false);
      return false;
    }
    void cancel(const output::AsyncMaintenanceRequest&) noexcept override {
      assert(false);
    }
  } port;
  const auto config = policy();
  auto lifecycle = automaticLifecycle(config);
  output::OutputManualControl manual(config, lifecycle);
  rt::RuntimeOutputAdmission grant{
      11U, 22U,
      [](const void*, auto endpoint, auto generation, auto now) noexcept {
        return endpoint == 1U && generation == 22U && now < 100U;
      },
      nullptr};
  const auto read = [&](const auto* g, bool ready, bool safety, bool normal, std::uint64_t now) {
    return rt::makeRuntimeAsyncContext(config, lifecycle, manual, &port, g, ready, safety, normal,
                                       now);
  };
  assert(read(static_cast<const rt::RuntimeOutputAdmission*>(nullptr), true, true, true, 10U)
             .configuration_generation == 0U);
  auto context = read(&grant, true, true, true, 10U);
  assert(context.configuration_generation == 22U && context.endpoints[0].admitted &&
         !context.endpoints[1].admitted && !context.endpoints[2].admitted);
  const auto revision = context.endpoints[0].revision;
  assert(
      manual.requestHeld(output::OutputEndpointRole::ExhaustFan, output::BinaryOutputState::On, 11U)
          .status == output::OutputManualRequestStatus::Accepted);
  assert(read(&grant, true, true, true, 12U).endpoints[0].revision != revision);
  assert(!read(&grant, true, true, true, 100U).endpoints[0].admitted);
  assert(!read(&grant, false, true, true, 12U).endpoints[0].admitted);
  assert(!read(&grant, true, false, true, 12U).endpoints[0].admitted);
  port.fresh = false;
  assert(!read(&grant, true, true, true, 12U).endpoints[0].admitted);
  port.fresh = true;
  lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation);
  assert(!read(&grant, true, true, true, 12U).endpoints[0].admitted);
  context = read(&grant, true, true, false, 12U);
  assert(context.mode == output::SupervisorMode::Disabled && context.endpoints[0].admitted);
}

void testConfigurationGenerationRebind() {
  const auto old = policy();
  auto lifecycle = automaticLifecycle(old);
  output::OutputManualControl manual(old, lifecycle);
  assert(
      manual.requestHeld(output::OutputEndpointRole::ExhaustFan, output::BinaryOutputState::On, 1U)
          .status == output::OutputManualRequestStatus::Accepted);
  const auto generation = lifecycle.generation();
  const auto next = output::makeSafeDefaultOutputPolicyConfig(11U, 12U, 13U);
  assert(!lifecycle.reconfigure(next) && !manual.reconfigure(next));
  assert(lifecycle.apply(output::OutputLifecycleCommand::DisableAutomation).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.reconfigure(next) && lifecycle.generation() > generation);
  assert(manual.reconfigure(next));
  assert(lifecycle.mode() == output::SupervisorMode::BootLocked);
  output::ManualIntent intent{};
  assert(!manual.consume(intent));
  assert(lifecycle.apply(output::OutputLifecycleCommand::BeginArming).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(lifecycle.apply(output::OutputLifecycleCommand::ArmingSucceeded).status ==
         output::OutputLifecycleTransitionStatus::Applied);
  assert(manual.ownerMode(output::OutputEndpointRole::ExhaustFan).endpoint == 11U);
  assert(!manual.held(output::OutputEndpointRole::ExhaustFan));
  (void)lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  assert(!lifecycle.reconfigure(old));
}

} // namespace

int main() {
  testConfigurationGenerationRebind();
  testRuntimeOwnerAdmissionContext();
  testPerEndpointRevision();
  testRoleMappingAndConsumeOnce();
  testBusyDoesNotReplacePendingCommand();
  testNonAutomaticModesDenyRequests();
  testInvalidConfigurationFailsClosed();
  testSequenceAdvancesAcrossConsumedRequests();
  testHeldModesAreIndependentAndExplicitlyReleased();
  testHeldAndPendingCannotSurviveLifecycleGeneration();
  testAutoReleaseAndHeldRequestDiscardSupersededOneShot();
  testHeldManualSafetyAndAutoArbitration();
  testOwnerCommandContextAndReplay();
  testAdmittedOwnerMailbox();
  return 0;
}
