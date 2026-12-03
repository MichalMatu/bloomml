#include "../lab/IpoScenarioAdapters.h"
#include "../lab/IpoTrace.h"
#include "climate/ClimateRuntimeController.h"
#include "climate/application/ClimateApplication.h"
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/output/ConfiguredOutputPolicies.h"
#include "climate/output/OutputExecutionTelemetry.h"
#include "climate/output/supervisor/ClimateOutputSupervisorSink.h"
#include "climate/runtime/profile/IpoProfileWire.h"

#include <cassert>

using namespace bloomml::test_lab;

static CommandTrace runProfileVerticalHost(const profile::DurableIpoProfile& decoded,
                                           LabShadowInference* inference) {
  assert(!ipo::assessCrowPanelReference(decoded.graph).apply_authorized);
  RecordingTransport fake;
  output::ConfiguredOutputEquipment::Bindings bindings{};
  for (std::uint16_t i = 1U; i <= 3U; ++i)
    bindings[i - 1U] = {ipo::Driver::Rf433BinarySocket, i, i, i, &fake};
  output::ConfiguredOutputEquipment equipment(decoded.graph, bindings, 3U);
  assert(equipment.valid());
  output::ConfiguredOutputPolicies policies(equipment);
  output::OutputStateStore store;
  const std::array<output::OutputEndpointId, output::kOutputEndpointCapacity> endpoints{1U, 2U, 3U};
  assert(store.configure(endpoints, 3U));
  output::ConfiguredOutputTransport transport(equipment);
  output::OutputSupervisorResolver resolver(policies.config());
  output::OutputSupervisorExecutor executor(transport, store, policies.config());
  io::ClimateOutputSupervisorSink sink(equipment.semantic(), resolver, executor, store);
  ProfileSnapshot source(decoded, equipment.capabilities());
  climate::ClimateRuntimeConfig config{};
  config.mode = inference ? climate::ClimatePolicyMode::MlShadow : climate::ClimatePolicyMode::Rule;
  climate::ClimateRuntimeController process(inference, config);
  io::ClimateApplication app(process, source, sink);
  climate::ClimateRuntimeDecision decision{};
  io::ClimateOutputSupervisorCycleContext context{};
  const auto frames = mintFaultSequence(decoded.schedule.sensor_timeout_ms);
  auto setFrame = [&](const ScenarioFrame& frame) {
    source.frame = frame;
    fake.fail = frame.transport_fails;
    fake.now_ms = frame.time_ms;
    const auto time = frame.time_ms;
    io::ClimateScheduleConfigSnapshot projected{};
    assert(runtime::projectRuntimeSchedule(source.frame.hour, decoded.schedule, projected));
    context.schedule.metadata = {time, time, output::OutputSource::Schedule,
                                 output::OutputReason::ScheduleRequest};
    assert(output::setEndpointIntent(context.schedule.endpoints[0], 2U,
                                     projected.schedule.light_level));
    sink.setCycleContext(context);
  };
  auto observe = [&](std::uint64_t time) {
    output::OutputSupervisorCycleInput cycle{};
    cycle.monotonic_ms = time;
    cycle.control = sink.lastControlIntent();
    cycle.schedule = context.schedule;
    output::OutputExecutionTelemetrySnapshot snapshot{};
    assert(output::buildOutputExecutionTelemetry(cycle, sink.lastResolution(), store, true, false,
                                                 output::OutputLifecycleEvent::Boot, true,
                                                 snapshot));
    assert(snapshot.endpoint_count == 3U);
    for (unsigned i = 0; i < snapshot.endpoint_count; ++i) {
      assert(snapshot.endpoints[i].physical_state == output::PhysicalOutputState::Unknown);
      assert(!snapshot.endpoints[i].physical_independent);
    }
    return snapshot;
  };
  auto endpoint = [](const output::OutputExecutionTelemetrySnapshot& snapshot,
                     output::OutputEndpointId id) {
    for (unsigned i = 0; i < snapshot.endpoint_count; ++i)
      if (snapshot.endpoints[i].endpoint == id)
        return snapshot.endpoints[i];
    assert(false);
    return output::OutputEndpointExecutionTelemetry{};
  };
  setFrame(frames[0]);
  const auto day = app.tick(frames[0].time_ms, decision);
  assert(day.input_sampled && day.command_applied);
  assert(!decision.authoritative_ml);
  assert(decision.ml_evaluated == (inference != nullptr));
  assert(source.last.targets.co2_enabled && source.last.targets.co2_ppm == 900.0F);
  assert(source.last.schedule.light_level == 1.0F);
  assert(decision.rule.safe.exhaust_fan > 0.0F);
  assert(decision.rule.safe.co2_doser == 0.0F);
  const auto* fan = store.find(1U);
  // Requested intent belongs to the sink/resolver. The executor records
  // resolved commands and attempts, not the coordinator's desired snapshot.
  bool requested_fan = false;
  for (const auto& intent : sink.lastControlIntent().endpoints)
    if (intent.endpoint == 1U)
      requested_fan = intent.level > 0.0F;
  assert(requested_fan);
  assert(fan && fan->has_resolved && fan->has_attempt && fan->has_successful_command);
  assert(fan->last_successful_command.state == output::BinaryOutputState::On);
  assert(fake.calls > 0U);
  for (auto ep : {1U, 2U, 3U}) {
    const auto* state = store.find(ep);
    assert(state && state->physical.state == output::PhysicalOutputState::Unknown);
    assert(!state->physical.has_independent_feedback);
  }
  const auto day_observer = observe(frames[0].time_ms);
  emitTrace(frames[0], source.last, day, decision, day_observer);
  const auto fan_observed = endpoint(day_observer, 1U);
  assert(fan_observed.control.active && fan_observed.control.level > 0.0F);
  assert(fan_observed.resolved && fan_observed.attempted_this_cycle);
  assert(fan_observed.transport_status == output::TransportStatus::Completed);
  assert(fan_observed.last_command_known &&
         fan_observed.last_command_state == output::BinaryOutputState::On);
  const auto lamp_day = endpoint(day_observer, 2U);
  assert(lamp_day.schedule.active && lamp_day.schedule.level == 1.0F);
  assert(lamp_day.last_command_known &&
         lamp_day.last_command_state == output::BinaryOutputState::On);
  setFrame(frames[1]);
  const auto night = app.tick(frames[1].time_ms, decision);
  assert(night.input_sampled && !source.last.targets.co2_enabled);
  assert(!decision.authoritative_ml && !decision.ml_evaluated);
  if (inference)
    assert(night.runtime_status == climate::ClimateRuntimeStatus::MlInferenceFailed);
  assert(source.last.schedule.light_level == 0.0F);
  const auto night_observer = observe(frames[1].time_ms);
  emitTrace(frames[1], source.last, night, decision, night_observer);
  const auto lamp_night = endpoint(night_observer, 2U);
  assert(lamp_night.schedule.active && lamp_night.schedule.level == 0.0F);
  assert(lamp_night.last_command_known &&
         lamp_night.last_command_state == output::BinaryOutputState::Off);
  setFrame(frames[2]);
  const auto stale = app.tick(frames[2].time_ms, decision);
  assert(stale.input_sampled && !source.last.measurements.air_temperature_c.valid);
  assert(!decision.authoritative_ml && !decision.ml_evaluated);
  if (inference)
    assert(stale.runtime_status == climate::ClimateRuntimeStatus::MlInferenceFailed);
  assert(decision.rule.safe.exhaust_fan == 0.0F);
  assert(decision.rule.safe.humidifier == 0.0F);
  const auto stale_observer = observe(frames[2].time_ms);
  emitTrace(frames[2], source.last, stale, decision, stale_observer);
  const auto held = endpoint(stale_observer, 1U);
  assert(held.held_by_dwell && held.last_command_state == output::BinaryOutputState::On);
  // After dwell expiry the OFF attempt fails. It must not be recorded as
  // a successful command or independent physical state.
  setFrame(frames[3]);
  const auto failed = app.tick(frames[3].time_ms, decision);
  emitTrace(frames[3], source.last, failed, decision, observe(frames[3].time_ms));
  assert(failed.io_status == climate::ClimateLoopIoStatus::ActuatorApplyFailed);
  assert(failed.fail_safe_attempted && !failed.fail_safe_applied);
  assert(app.actuatorFaultLatched());
  const auto* failed_fan = store.find(1U);
  assert(failed_fan && failed_fan->last_transport.status == output::TransportStatus::Failed);
  assert(failed_fan->last_successful_command.state == output::BinaryOutputState::On);
  assert(failed_fan->physical.state == output::PhysicalOutputState::Unknown);
  assert(!failed_fan->physical.has_independent_feedback);
  assert(!ipo::assessCrowPanelReference(decoded.graph).apply_authorized);
  assert(!decision.authoritative_ml);
  if (inference)
    assert(inference->calls == 4U && decision.ml_evaluated);
  return fake.trace;
}

void testProfileVerticalHost(const profile::DurableIpoProfile& decoded) {
  const auto rule = runProfileVerticalHost(decoded, nullptr);
  LabShadowInference inference;
  const auto shadow = runProfileVerticalHost(decoded, &inference);
  assert(!rule.empty());
  assert(rule == shadow); // every attempted endpoint/state, including fail-safe
}
