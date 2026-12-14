#include "climate/runtime/core/RealInputRuntimeCoordinator.h"
#include "climate/output/ConfiguredOutputEquipment.h"

#include "climate/application/ClimateApplication.h"
#include "climate/application/ClimateInputContracts.h"
#include "climate/output/LampSafety.h"
#include "climate/output/OutputBindings.h"
#include "climate/output/OutputExecutionTelemetry.h"
#include "climate/output/OutputStateStore.h"
#include "climate/output/control/OutputAutomationControl.h"
#include "climate/output/control/OutputMaintenanceControl.h"
#include "climate/output/control/OutputManualControl.h"
#include "climate/output/lifecycle/OutputLifecycleExecutor.h"
#include "climate/output/lifecycle/OutputRuntimeLifecycleControl.h"
#include "climate/output/lifecycle/OutputSupervisorLifecycle.h"
#include "climate/output/persistence/OutputPersistenceCoordinator.h"
#include "climate/output/supervisor/ClimateOutputSupervisorSink.h"
#include "climate/runtime/admin/CycleSnapshotMailbox.h"
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
#include "climate/runtime/admin/EspLocalHttpPanel.h"
#endif
#ifdef BLOOMML_LAB_NATIVE_HTTPS_COMPILE
#include "climate/runtime/admin/EspNativeAdmin.h"
#endif
#include "climate/runtime/RuntimeBuildConfig.h"
#include "climate/runtime/console/Stage28ServiceConsole.h"
#include "climate/runtime/core/RuntimeOutputAdmission.h"
#include "climate/runtime/core/RuntimeOutputTransport.h"
#include "climate/runtime/diagnostics/RfDiagnostics.h"
#include "climate/runtime/diagnostics/Stage28eDiagnosticsCore.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include "climate/runtime/schedule/ScheduleIntentAdapter.h"
#ifdef BLOOMML_WIFI_PROVISIONING
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#include <cstring>
#endif
#include "climate/runtime/telemetry/RuntimeOutputTelemetryLog.h"
#include "climate/runtime/telemetry/TelemetryReporter.h"

#include <esp_log.h>
#include <esp_timer.h>

namespace growbox::app::climate_io::runtime {
namespace {

constexpr char kTag[] = "climate_stage27";

} // namespace

void RealInputRuntimeCoordinator::tick(std::uint64_t loop_started_us) noexcept {
  const std::uint64_t now_ms = loop_started_us / 1000U;
  if (services_.outputs.equipment && services_.outputs.equipment->valid()) {
    const auto& policy = services_.outputs.equipment->policy();
    const auto* lamp =
        output::findOutputPolicyRole(policy, output::OutputEndpointRole::ScheduledLight);
    const auto* fan = output::findOutputPolicyRole(policy, output::OutputEndpointRole::ExhaustFan);
    services_.outputs.lamp_endpoint = lamp ? lamp->endpoint : output::kInvalidOutputEndpoint;
    services_.outputs.exhaust_endpoint = fan ? fan->endpoint : output::kInvalidOutputEndpoint;
  }

  const std::uint64_t console_started_us = static_cast<std::uint64_t>(esp_timer_get_time());
  services_.support.service_console.poll(now_ms);
  services_.support.timing.service_console.observe(
      static_cast<std::uint64_t>(esp_timer_get_time()) - console_started_us);

  const std::uint64_t rf_started_us = static_cast<std::uint64_t>(esp_timer_get_time());
  services_.support.rf_diagnostics.tick(now_ms);
  services_.support.timing.rf_tick.observe(static_cast<std::uint64_t>(esp_timer_get_time()) -
                                           rf_started_us);

  ::growbox::climate::ClimateLoopResult loop_result{};
  ::growbox::climate::ClimateRuntimeDecision decision{};
  stage28d::LampSafetyDecision lamp_decision{};

  const std::uint64_t control_started_us = static_cast<std::uint64_t>(esp_timer_get_time());
  bool real_transport_active_this_cycle = services_.outputs.execution_status.transport_available;

  ClimateWallClockSnapshot rtc_snapshot{};
  ::growbox::climate::MeasuredValue safety_temperature{};
  const bool rtc_sampled =
      services_.inputs.clock.sample(now_ms, rtc_snapshot) && rtc_snapshot.valid;
  if (!services_.inputs.lamp_temperature.sample(now_ms, safety_temperature)) {
    safety_temperature = {};
  }

  output::ScheduleIntent schedule_intent{};
  const std::uint64_t schedule_sequence = cycle_state_.nextOutputIntentSequence();
  const bool schedule_intent_ready =
      rtc_sampled && buildScheduleIntent(now_ms, rtc_snapshot, schedule_sequence,
                                         services_.inputs.profile.active(),
                                         services_.outputs.lamp_endpoint, schedule_intent);
  if (!schedule_intent_ready) {
    schedule_intent = {};
    schedule_intent.metadata.sequence = schedule_sequence;
    schedule_intent.metadata.monotonic_ms = now_ms;
    schedule_intent.metadata.source = output::OutputSource::Schedule;
    schedule_intent.metadata.reason = output::OutputReason::ScheduleRequest;
    if (output::isValidOutputEndpoint(services_.outputs.lamp_endpoint))
      (void)output::setEndpointIntent(schedule_intent.endpoints[0], services_.outputs.lamp_endpoint,
                                      0.0F);
  }

  const float scheduled_light = output::endpointIntentActive(schedule_intent.endpoints[0])
                                    ? schedule_intent.endpoints[0].level
                                    : 0.0F;
  const stage28d::LampSafetyInput lamp_safety_input{
      scheduled_light, safety_temperature,
      services_.outputs.bindings_valid &&
          output::isValidOutputEndpoint(services_.outputs.exhaust_endpoint),
      now_ms};
  lamp_decision = services_.outputs.lamp_safety.evaluate(lamp_safety_input);

  stage28d::LampSafetyEnvelopeSnapshot safety_snapshot{};
  const bool safety_envelope_ready = stage28d::buildLampSafetyEnvelope(
      lamp_safety_input, lamp_decision, cycle_state_.nextOutputIntentSequence(),
      services_.outputs.lamp_endpoint, services_.outputs.exhaust_endpoint, safety_snapshot);
  if (services_.outputs.refresh_admission) {
    // At first admission require current temperature and no hard thermal
    // constraint; do not treat an unavailable sensor as a successful boot.
    bool hard_safety = false;
    for (const auto& ep : safety_snapshot.envelope.endpoints)
      hard_safety |= output::safetyConstraintActive(ep);
    services_.outputs.refresh_admission(services_.outputs.admission_owner, now_ms,
                                        safety_envelope_ready && !lamp_decision.thermal_latched &&
                                            !hard_safety);
    real_transport_active_this_cycle = services_.outputs.execution_status.transport_available;
  }
  // The explicitly isolated service boot does not run the automatic boot plan.
  // An invalid safety envelope still quarantines the maintenance path.
  bool hard_safety_active = false;
  for (const auto& ep : safety_snapshot.envelope.endpoints)
    hard_safety_active |= output::safetyConstraintActive(ep);
  const bool safety_reservation = safety_envelope_ready && hard_safety_active &&
                                  services_.outputs.execution_status.transport_available &&
                                  services_.outputs.supervisor_sink.safetyPending() &&
                                  !services_.outputs.lifecycle_executor.report().async_pending;
  if (!safety_reservation &&
      (!safety_envelope_ready || services_.outputs.runtime_lifecycle.transitionActive() ||
       services_.outputs.automation_control.transitionActive() ||
       services_.outputs.maintenance_control.transitionActive() ||
       services_.outputs.lifecycle.mode() != output::SupervisorMode::Automatic)) {
    if (!services_.outputs.supervisor_sink.cancelPending(now_ms)) {
      services_.outputs.execution_status.output_ready = false;
      if (!services_.outputs.runtime_lifecycle.requestFault(now_ms, schedule_intent))
        services_.outputs.execution_status.transport_available = false;
    }
  }
  if (!safety_envelope_ready && services_.outputs.lifecycle.maintenanceOnly()) {
    (void)services_.outputs.lifecycle.apply(output::OutputLifecycleCommand::EnterFault);
  }
  if (!safety_envelope_ready && services_.outputs.execution_status.transport_available &&
      services_.outputs.lifecycle.mode() != output::SupervisorMode::FaultLocked) {
    ESP_LOGE(kTag, "Lamp safety envelope build failed; requesting supervisor fault containment");
    if (!services_.outputs.runtime_lifecycle.requestFault(now_ms, schedule_intent)) {
      ESP_LOGE(kTag, "Supervisor fault request failed; disabling physical transport");
      services_.outputs.execution_status.transport_available = false;
    }
    services_.outputs.execution_status.output_ready = false;
  } else if (safety_envelope_ready && services_.outputs.execution_status.transport_available &&
             !services_.outputs.lifecycle.maintenanceOnly() &&
             services_.outputs.lifecycle.mode() == output::SupervisorMode::BootLocked &&
             !services_.outputs.runtime_lifecycle.transitionActive()) {
    if (!services_.outputs.runtime_lifecycle.beginBoot(now_ms, schedule_intent)) {
      ESP_LOGE(kTag, "Supervisor boot plan failed to start; disabling physical transport");
      services_.outputs.execution_status.transport_available = false;
      services_.outputs.execution_status.output_ready = false;
    }
  }

  // Runtime boot/recovery/fault owns the lifecycle executor only while its own transition is
  // active. Automation/maintenance retain executor ownership outside those windows. Hard safety
  // defers lifecycle TX and remains executable by the supervisor resolver below.
  struct AsyncCycle {
    RealInputRuntimeOutputServices& outputs;
    bool safety_valid;
  } async_cycle{services_.outputs, safety_envelope_ready};
  const auto readAsync = [](const void* ctx, std::uint64_t now) noexcept {
    const auto& cycle = *static_cast<const AsyncCycle*>(ctx);
    const auto& o = cycle.outputs;
    if (!o.equipment || !o.equipment->valid() || !o.bindings_valid)
      return output::AsyncSupervisorContext{};
    return makeRuntimeAsyncContext(
        o.equipment->policy(), o.lifecycle, o.manual_control, o.normal_async, o.admission,
        o.execution_status.transport_available, cycle.safety_valid, false, now);
  };
  services_.outputs.lifecycle_executor.setAsyncContextReader(readAsync, &async_cycle);
  bool control_services_valid = true;
  const auto runtime_report =
      services_.outputs.runtime_lifecycle.tick(now_ms, safety_snapshot.envelope);
  if (runtime_report.status == output::OutputRuntimeLifecycleStatus::Invalid) {
    control_services_valid = false;
  }
  if (!services_.outputs.runtime_lifecycle.transitionActive()) {
    const auto automation_report = services_.outputs.automation_control.tick(
        now_ms, schedule_intent, safety_snapshot.envelope);
#ifdef BLOOMML_LAB_NATIVE_HTTPS_COMPILE
    if (services_.support.native_admin != nullptr) {
      services_.support.native_admin->beforeMaintenanceTick(now_ms, services_.support.socket_ready,
                                                            rtc_sampled);
    }
#endif
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    if (services_.support.local_rf_panel)
      services_.support.local_rf_panel->beforeMaintenanceTick(
          services_.support.rf_diagnostics.ready());
#endif
    const auto maintenance_report =
        services_.outputs.maintenance_control.tick(now_ms, safety_snapshot.envelope);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
    if (services_.support.local_rf_panel)
      services_.support.local_rf_panel->afterMaintenanceTick(
          services_.support.rf_diagnostics.ready());
#endif
#ifdef BLOOMML_LAB_NATIVE_HTTPS_COMPILE
    if (services_.support.native_admin != nullptr) {
      services_.support.native_admin->afterMaintenanceTick(services_.support.socket_ready);
    }
#endif
    if (automation_report.status == output::OutputAutomationControlStatus::Invalid ||
        maintenance_report.status == output::OutputMaintenanceStatus::Invalid) {
      control_services_valid = false;
    }
  }
  services_.outputs.lifecycle_executor.setAsyncContextReader(nullptr, nullptr);
  if (!control_services_valid) {
    ESP_LOGE(kTag, "Output control service invalid; disabling physical transport");
    services_.outputs.execution_status.transport_available = false;
    services_.outputs.execution_status.output_ready = false;
  }

  services_.outputs.execution_status.output_ready =
      services_.outputs.execution_status.transport_available &&
      services_.outputs.runtime_lifecycle.bootCompleted() &&
      services_.outputs.lifecycle.mode() != output::SupervisorMode::FaultLocked;

  // Apply authenticated mailbox commands on the existing serialized owner.
  // Read service and physical binding independently; no HTTP task writes.
  const auto& o = services_.outputs;
  if (o.command_ingress && o.command_ingress->mailbox && o.command_ingress->sessions &&
      o.command_ingress->live_service) {
    const auto& ingress = *o.command_ingress;
    output::OwnerOutputContext live{};
    if (o.admission) {
      live.boot_id = o.admission->boot_id;
      live.configuration_generation = o.admission->configuration_generation;
    }
    live.now_ms = now_ms;
    live.output_admitted =
        o.admission && o.equipment && o.equipment->valid() && o.bindings_valid &&
        safety_envelope_ready && o.execution_status.output_ready &&
        o.lifecycle.mode() == output::SupervisorMode::Automatic && !o.lifecycle_executor.active() &&
        !o.automation_control.transitionActive() && !o.maintenance_control.transitionActive();
    const auto qualified = [&](output::OutputEndpointId endpoint,
                               output::OwnerOutputAction) noexcept {
      const auto* route = o.equipment->route(endpoint);
      if (!route || !o.state_store.find(endpoint) || !o.admission->permits(endpoint, now_ms))
        return false;
      if (route->driver == ::growbox::ipo::Driver::ShellySwitchMeter)
        // Admit the authenticated intent for the bound endpoint. The existing
        // supervisor dispatcher owns fresh evidence and exclusive RPC admission.
        return o.normal_async && o.normal_async->handles(endpoint) &&
               o.normal_async->admitsSupervisor(endpoint);
      return route->driver == ::growbox::ipo::Driver::Rf433BinarySocket &&
             (!o.normal_async || !o.normal_async->handles(endpoint));
    };
    (void)ingress.mailbox->serviceQualified(o.manual_control, *ingress.sessions,
                                            ingress.live_service(ingress.context), live, qualified);
  }

  output::ManualIntent manual_intent{};
  (void)services_.outputs.manual_control.consume(manual_intent);

  ClimateOutputSupervisorCycleContext supervisor_context{};
  supervisor_context.mode = services_.outputs.lifecycle.mode();
  supervisor_context.schedule = schedule_intent;
  supervisor_context.manual = manual_intent;
  supervisor_context.safety = safety_snapshot.envelope;
  if (o.equipment && o.equipment->valid() && o.bindings_valid)
    supervisor_context.async = makeRuntimeAsyncContext(
        o.equipment->policy(), o.lifecycle, o.manual_control, o.normal_async, o.admission,
        o.execution_status.output_ready,
        safety_envelope_ready && !o.lifecycle_executor.active() &&
            !o.automation_control.transitionActive() && !o.maintenance_control.transitionActive(),
        true, now_ms);
  if (o.admission && o.equipment && o.equipment->valid() && o.bindings_valid &&
      safety_envelope_ready && hard_safety_active && o.execution_status.transport_available &&
      !o.lifecycle.maintenanceOnly() && !o.lifecycle_executor.report().async_pending &&
      o.lifecycle.mode() != output::SupervisorMode::Automatic) {
    supervisor_context.async =
        makeRuntimeAsyncContext(o.equipment->policy(), o.lifecycle, o.manual_control,
                                o.normal_async, o.admission, true, true, false, now_ms);
    supervisor_context.async.safety_only = true;
  }
  services_.outputs.supervisor_sink.setCycleContext(supervisor_context);

  ::growbox::climate::ClimateStepObservation step_observation{};
  auto* const observer = services_.support.cycle_observer;
  auto* const captured_step = &step_observation;
#if defined(BLOOMML_LOCAL_HTTP)
  static_assert(!runtime_config::kRealOutputsEnabled);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  static_assert(runtime_config::kRf433LoopbackEnabled);
#else
  static_assert(!runtime_config::kRf433LoopbackEnabled);
#endif
  static_assert(!runtime_config::kRf433RemoteCaptureEnabled);
  static_assert(!runtime_config::kThermalTestSequenceEnabled);
#endif
#if defined(BLOOMML_LAB_STAGE13) || defined(BLOOMML_LOCAL_HTTP)
  // Reuse the diagnostic-only fault observation in the physically locked
  // read-only HTTP profile. Keep fail-safe first, preserve the fault latch
  // and report unknown execution; never admit real output authority.
  const auto observation = services_.outputs.execution_status.transport_available
                               ? ::growbox::climate::ClimateFaultObservation::Disabled
                               : ::growbox::climate::ClimateFaultObservation::Enabled;
  loop_result = services_.application.tick(now_ms, decision, observation, captured_step);
#else
  loop_result = services_.application.tick(
      now_ms, decision, ::growbox::climate::ClimateFaultObservation::Disabled, captured_step);
#endif
  if (services_.outputs.execution_status.transport_available && !loop_result.command_applied &&
      !loop_result.command_pending && !services_.outputs.supervisor_sink.asynchronousPending() &&
      services_.outputs.lifecycle.mode() != output::SupervisorMode::FaultLocked) {
    ESP_LOGE(kTag, "Supervisor output apply failed; requesting lifecycle fault containment");
    if (!services_.outputs.runtime_lifecycle.requestFault(now_ms, schedule_intent)) {
      ESP_LOGE(kTag, "Lifecycle fault containment failed to start; disabling physical transport");
      services_.outputs.execution_status.transport_available = false;
    }
    services_.outputs.execution_status.output_ready = false;
  }

  if ((!services_.outputs.persistence_suspended || !*services_.outputs.persistence_suspended) &&
      services_.outputs.persistence.valid() && persistence_retry_state_.due(now_ms)) {
    const auto persistence_status = services_.outputs.persistence.syncFromStateStore(
        services_.outputs.state_store, real_transport_active_this_cycle);
    if (persistence_status == output::OutputPersistenceCoordinatorStatus::StoreError) {
      if (persistence_retry_state_.onFailure(now_ms)) {
        ESP_LOGW(kTag,
                 "Output persistence write failed attempts=%lu successes=%lu retry_in_ms=%llu",
                 static_cast<unsigned long>(services_.outputs.persistence.writeAttemptCount()),
                 static_cast<unsigned long>(services_.outputs.persistence.writeSuccessCount()),
                 static_cast<unsigned long long>(persistence_retry_state_.delayMs()));
      }
    } else {
      const bool recovered = persistence_retry_state_.errorActive();
      if (persistence_status == output::OutputPersistenceCoordinatorStatus::InvalidPolicy ||
          persistence_status == output::OutputPersistenceCoordinatorStatus::InvalidStateStore) {
        ESP_LOGE(kTag, "Output persistence synchronization invalid status=%u",
                 static_cast<unsigned>(persistence_status));
      } else if (recovered) {
        ESP_LOGI(kTag, "Output persistence recovered attempts=%lu successes=%lu",
                 static_cast<unsigned long>(services_.outputs.persistence.writeAttemptCount()),
                 static_cast<unsigned long>(services_.outputs.persistence.writeSuccessCount()));
      }
      persistence_retry_state_.onSuccess();
    }
  }
  if (observer != nullptr) {
    auto evidence = admin::makeCycleEvidence(step_observation, loop_result, decision);
    evidence.rtc = rtc_sampled ? rtc_snapshot : ClimateWallClockSnapshot{};
    if (services_.support.last_ntp_sync_unix_s != nullptr) {
      evidence.local_clock_visible = true;
      evidence.last_ntp_sync_unix_s = *services_.support.last_ntp_sync_unix_s;
    }
    evidence.supervisor = {true, services_.outputs.lifecycle.mode(),
                           services_.outputs.execution_status.transport_available,
                           services_.outputs.execution_status.output_ready};
    evidence.outputs = admin::captureOutputHistory(services_.outputs.state_store, now_ms);
    // Observe the existing owner after lifecycle and execution, without
    // publishing a command grant or inferring mode from the resolver source.
    for (std::size_t i = 0; i < evidence.outputs.count; ++i) {
      auto& entry = evidence.outputs.entries[i];
      const auto* equipment = services_.outputs.equipment;
      if (equipment && equipment->valid() && services_.outputs.bindings_valid) {
        const auto* configured = equipment->configured(entry.endpoint);
        const auto* route = equipment->route(entry.endpoint);
        const auto* policy = output::findOutputPolicyEndpoint(equipment->policy(), entry.endpoint);
        if (configured && route && policy && route->adapter &&
            configured->driver == ::growbox::ipo::Driver::Rf433BinarySocket &&
            route->driver == configured->driver && route->locator == configured->physical_locator &&
            route->locator >= 1U && route->locator <= 3U) {
          entry.rf_slot = static_cast<std::uint8_t>(route->locator);
          entry.rf_role = policy->role;
          entry.rf_min_on_ms = configured->min_on_ms;
          entry.rf_min_off_ms = configured->min_off_ms;
        }
      }
      using Mode = admin::OutputHistoryEntry::ControlMode;
      const auto mode = services_.outputs.manual_control.endpointMode(entry.endpoint);
      if (mode.endpoint != entry.endpoint)
        continue;
      entry.control_mode =
          mode.valid && evidence.supervisor.output_ready && evidence.supervisor.transport_available
              ? (mode.manual ? Mode::Manual : Mode::Auto)
              : Mode::Locked;
      if (entry.control_mode == Mode::Manual)
        entry.manual_requested = mode.requested;
    }
    // Failed or latched cycles may retain an earlier resolution. Keep their
    // command history but do not label it as a new requested/resolved state.
    if ((loop_result.command_applied || loop_result.command_pending) &&
        (loop_result.io_status == ::growbox::climate::ClimateLoopIoStatus::Ok ||
         loop_result.io_status == ::growbox::climate::ClimateLoopIoStatus::InputUnavailable)) {
      (void)admin::attachOutputResolution(evidence.outputs,
                                          services_.outputs.supervisor_sink.lastResolution());
    }
    evidence.health.wifi = admin::projectWifi(false, false, now_ms);
#ifdef BLOOMML_WIFI_PROVISIONING
    if (services_.support.wifi != nullptr) {
      const auto& wifi = *services_.support.wifi;
      evidence.health.wifi =
          admin::projectWifi(std::strcmp(wifi.status(), "started") == 0, wifi.ready(), now_ms);
    }
#endif
    if (services_.support.storage_logger != nullptr)
      evidence.health.storage =
          admin::projectStorage(services_.support.storage_logger->status(), now_ms);
    if (services_.support.profile_readback != nullptr)
      evidence.health.profile =
          admin::projectProfile(services_.support.profile_readback->readback(), now_ms);
    (void)observer->publish(now_ms, evidence);
  }
  services_.support.timing.control_cycle.observe(static_cast<std::uint64_t>(esp_timer_get_time()) -
                                                 control_started_us);

  if (cycle_state_.telemetryDue()) {
    const std::uint64_t telemetry_started_us = static_cast<std::uint64_t>(esp_timer_get_time());
    output::OutputSupervisorCycleInput telemetry_cycle{};
    telemetry_cycle.mode = services_.outputs.lifecycle.mode();
    telemetry_cycle.monotonic_ms = now_ms;
    telemetry_cycle.control = services_.outputs.supervisor_sink.lastControlIntent();
    telemetry_cycle.schedule = schedule_intent;
    telemetry_cycle.manual = manual_intent;
    telemetry_cycle.safety = safety_snapshot.envelope;

    const auto lifecycle_report = services_.outputs.lifecycle_executor.report();
    output::OutputExecutionTelemetrySnapshot output_telemetry{};
    const bool output_telemetry_ready = output::buildOutputExecutionTelemetry(
        telemetry_cycle, services_.outputs.supervisor_sink.lastResolution(),
        services_.outputs.state_store, services_.outputs.execution_status.transport_available,
        lifecycle_report.active, lifecycle_report.event,
        services_.outputs.automation_control.requestedEnabled(), output_telemetry);
    output_telemetry.safety_latched = lamp_decision.thermal_latched;
    output_telemetry.safety_reason_code = static_cast<std::uint32_t>(lamp_decision.reason);
    if (!output_telemetry_ready) {
      ESP_LOGE(kTag, "Output execution telemetry snapshot build failed");
    }

    services_.support.telemetry_reporter.record(now_ms, loop_result, decision, output_telemetry,
                                                step_observation);
    logOutputExecutionTelemetry(output_telemetry, services_.outputs.transport.transmitCount(),
                                services_.outputs.transport.transmitErrorCount());

    services_.support.timing.telemetry.observe(static_cast<std::uint64_t>(esp_timer_get_time()) -
                                               telemetry_started_us);
  }

  services_.support.timing.loop_active.observe(static_cast<std::uint64_t>(esp_timer_get_time()) -
                                               loop_started_us);
}

} // namespace growbox::app::climate_io::runtime
