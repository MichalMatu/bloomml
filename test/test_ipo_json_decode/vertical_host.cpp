#include "IpoInputReadingRegistry.h"
#include "climate/ClimateRuntimeController.h"
#include "climate/application/ClimateApplication.h"
#include "climate/output/ConfiguredOutputEquipment.h"
#include "climate/output/ConfiguredOutputPolicies.h"
#include "climate/output/OutputExecutionTelemetry.h"
#include "climate/output/supervisor/ClimateOutputSupervisorSink.h"
#include "climate/runtime/profile/IpoProfileWire.h"

#include <cassert>
#include <limits>
#include <utility>
#include <vector>

namespace {
namespace ipo = growbox::ipo;
namespace io = growbox::app::climate_io;
namespace runtime = io::runtime;
namespace profile = runtime::profile;
namespace output = growbox::app::output;
namespace climate = growbox::climate;

// Host fixture only: substitute readings and time, preserve selector,
// schedule projection, Process and the configured supervisor.
class ProfileSnapshot final : public io::ClimateSnapshotProvider {
public:
  ProfileSnapshot(const profile::DurableIpoProfile& p, climate::ClimateCapabilities caps)
      : profile_(p), readings_(p.graph), caps_(caps) {}
  bool snapshot(std::uint64_t, io::ClimateInputSnapshot& out) noexcept override {
    readings_.clear();
    assert(
        readings_.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Temperature, 24.0, age_ms, true));
    assert(readings_.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Humidity, 58.0, 0U, true));
    assert(readings_.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Co2, 1900.0, 0U, true));
    const auto& schedule = profile_.schedule;
    io::ClimateScheduleConfigSnapshot projected{};
    if (!runtime::projectRuntimeSchedule(hour, schedule, projected))
      return false;
    const auto measure = [&](ipo::SignalRole role) -> climate::MeasuredValue {
      const auto s = readings_.select(role, schedule.sensor_timeout_ms);
      if (!s.usable())
        return {};
      return {static_cast<float>(s.value), true, s.age_ms};
    };
    out = {};
    out.measurements.air_temperature_c = measure(ipo::SignalRole::InsideTemperature);
    out.measurements.relative_humidity_pct = measure(ipo::SignalRole::InsideHumidity);
    out.measurements.co2_ppm = measure(ipo::SignalRole::InsideCo2);
    out.targets = projected.targets;
    out.schedule = projected.schedule;
    out.humidity_control_mode = projected.humidity_control_mode;
    out.sensor_timeout_ms = projected.sensor_timeout_ms;
    out.capabilities = caps_;
    last = out;
    return true;
  }
  std::uint8_t hour{12U};
  std::uint64_t age_ms{0U};
  io::ClimateInputSnapshot last{};

private:
  const profile::DurableIpoProfile& profile_;
  ipo::InputReadingRegistry readings_;
  climate::ClimateCapabilities caps_;
};

using CommandTrace = std::vector<std::pair<output::OutputEndpointId, output::BinaryOutputState>>;

// Host-only inference double: valid proposal, provider failure, nonfinite
// proposal, then recovery. It never substitutes the production Rule.
class LabShadowInference final : public climate::ClimateInferenceProvider {
public:
  bool infer(const climate::ClimateFeatureVector&,
             climate::ClimatePolicyRequest& request) noexcept override {
    ++calls;
    request.exhaust_fan = 1.0F;
    request.humidifier = 1.0F;
    request.co2_doser = 1.0F;
    if (calls == 2U)
      return false;
    if (calls == 3U)
      request.exhaust_fan = std::numeric_limits<float>::quiet_NaN();
    return true;
  }
  unsigned calls{0U};
};

class RecordingTransport final : public output::OutputTransport {
public:
  output::TxResult send(const output::OutputCommand& command) noexcept override {
    assert(command.endpoint >= 1U && command.endpoint <= 3U);
    ++calls;
    trace.emplace_back(command.endpoint, command.state);
    if (fail)
      return {output::TransportStatus::Failed, output::TransportError::Unavailable};
    return {output::TransportStatus::Completed, output::TransportError::None};
  }
  unsigned calls{0U};
  bool fail{false};
  CommandTrace trace{};
};
} // namespace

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
  auto setSchedule = [&](std::uint64_t time) {
    io::ClimateScheduleConfigSnapshot projected{};
    assert(runtime::projectRuntimeSchedule(source.hour, decoded.schedule, projected));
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
  setSchedule(300000U);
  const auto day = app.tick(300000U, decision);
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
  const auto day_observer = observe(300000U);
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
  source.hour = 23U;
  setSchedule(301000U);
  const auto night = app.tick(301000U, decision);
  assert(night.input_sampled && !source.last.targets.co2_enabled);
  assert(!decision.authoritative_ml && !decision.ml_evaluated);
  if (inference)
    assert(night.runtime_status == climate::ClimateRuntimeStatus::MlInferenceFailed);
  assert(source.last.schedule.light_level == 0.0F);
  const auto lamp_night = endpoint(observe(301000U), 2U);
  assert(lamp_night.schedule.active && lamp_night.schedule.level == 0.0F);
  assert(lamp_night.last_command_known &&
         lamp_night.last_command_state == output::BinaryOutputState::Off);
  source.age_ms = decoded.schedule.sensor_timeout_ms + 1U;
  setSchedule(302000U);
  const auto stale = app.tick(302000U, decision);
  assert(stale.input_sampled && !source.last.measurements.air_temperature_c.valid);
  assert(!decision.authoritative_ml && !decision.ml_evaluated);
  if (inference)
    assert(stale.runtime_status == climate::ClimateRuntimeStatus::MlInferenceFailed);
  assert(decision.rule.safe.exhaust_fan == 0.0F);
  assert(decision.rule.safe.humidifier == 0.0F);
  const auto held = endpoint(observe(302000U), 1U);
  assert(held.held_by_dwell && held.last_command_state == output::BinaryOutputState::On);
  // After dwell expiry the OFF attempt fails. It must not be recorded as
  // a successful command or independent physical state.
  fake.fail = true;
  setSchedule(600000U);
  const auto failed = app.tick(600000U, decision);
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
