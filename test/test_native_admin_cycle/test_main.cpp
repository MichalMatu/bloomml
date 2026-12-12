#include "climate/runtime/admin/CycleSnapshotMailbox.h"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace growbox::app::climate_io::runtime::admin;

namespace {

void check(bool condition) {
  if (!condition)
    std::abort();
}

void testFreshnessAndIdentity() {
  CycleSnapshotMailbox mailbox(1U);
  CycleSnapshot result{};
  check(mailbox.read(0U, 100U, result) == SnapshotReadStatus::Unavailable);

  CycleEvidence evidence{};
  evidence.process_ran = true;
  evidence.result.input_sampled = true;
  evidence.input.state.measurements.air_temperature_c = {22.0F, true, 7U};
  check(mailbox.publish(100U, evidence));
  check(mailbox.read(200U, 100U, result) == SnapshotReadStatus::Fresh);
  check(result.generation == 1U && result.boot_id == 1U);
  check(result.evidence.input.state.measurements.air_temperature_c.age_ms == 7U);
  check(mailbox.read(201U, 100U, result) == SnapshotReadStatus::Stale);
  check(result.generation == 0U);
  check(mailbox.read(99U, 100U, result) == SnapshotReadStatus::Unavailable);
  check(!mailbox.publish(99U, evidence));
  check(!mailbox.publish(kMaxWireInteger + 1U, evidence));
  evidence.process_ran = false;
  check(!mailbox.publish(101U, evidence));
  evidence.result.input_sampled = false;
  evidence.result.fail_safe_applied = true;
  check(!mailbox.publish(101U, evidence));
  evidence.result.fail_safe_applied = false;
  check(mailbox.publish(101U, evidence));
  check(mailbox.read(101U, 0U, result) == SnapshotReadStatus::Fresh);
  check(result.generation == 2U && !result.evidence.process_ran);

  CycleSnapshotMailbox invalid(0U);
  check(!invalid.publish(0U, evidence));
  CycleSnapshotMailbox reboot(2U);
  check(reboot.publish(0U, evidence));
  check(reboot.read(0U, 0U, result) == SnapshotReadStatus::Fresh);
  check(result.boot_id == 2U && result.generation == 1U);
}

void testCycleEvidenceProjection() {
  using namespace growbox::climate;
  ClimateStepObservation step{};
  ClimateLoopResult result{};
  ClimateRuntimeDecision decision{};
  decision.rule.safe.heater = 0.5F;
  decision.rule_goals.measurement_unusable = GoalTemperature;
  decision.ml_goals.no_equipment = GoalHumidity;
  decision.ml_evaluated = true;
  decision.ml.safe.heater = 0.75F;
  decision.execution.known_mask = ClimateExecutionKnownHeater;
  decision.execution.executed.heater = 1.0F;
  result.command_applied = true;
  auto evidence = makeCycleEvidence(step, result, decision);
  check(!evidence.process_ran && !evidence.ml_evaluated);
  check(evidence.execution.known_mask == ClimateExecutionKnownNone);

  step.process_ran = true;
  step.input.state.measurements.air_temperature_c = {20.0F, true, 1U};
  evidence = makeCycleEvidence(step, result, decision);
  check(evidence.process_ran && evidence.ml_evaluated);
  check(evidence.rule_safe.heater == 0.5F && evidence.ml_safe.heater == 0.75F);
  check(evidence.rule_goals.measurement_unusable == GoalTemperature);
  check(evidence.ml_goals.no_equipment == GoalHumidity);
  decision.ml_evaluated = false;
  const auto rule_only = makeCycleEvidence(step, result, decision);
  check(rule_only.rule_goals.measurement_unusable == GoalTemperature);
  check(rule_only.ml_goals.no_equipment == 0U);
  check(evidence.execution.known(ClimateExecutionKnownHeater));
  check(evidence.input.state.measurements.air_temperature_c.value == 20.0F);
  result.io_status = ClimateLoopIoStatus::ActuatorFaultLatched;
  evidence = makeCycleEvidence(step, result, decision);
  check(evidence.execution.known_mask == ClimateExecutionKnownNone);
  result.io_status = ClimateLoopIoStatus::ActuatorApplyFailed;
  result.command_applied = false;
  evidence = makeCycleEvidence(step, result, decision);
  check(evidence.execution.known_mask == ClimateExecutionKnownNone);
}

void testSupervisorEvidence() {
  using growbox::app::output::SupervisorMode;
  CycleSnapshotMailbox mailbox(4U);
  CycleEvidence evidence{};
  evidence.supervisor = {true, SupervisorMode::FaultLocked, false, false};
  check(mailbox.publish(100U, evidence));
  CycleSnapshot copy{};
  check(mailbox.read(100U, 0U, copy) == SnapshotReadStatus::Fresh);
  check(copy.evidence.supervisor.available);
  check(copy.evidence.supervisor.mode == SupervisorMode::FaultLocked);
  check(!copy.evidence.supervisor.output_ready);
  evidence.supervisor.output_ready = true;
  check(!mailbox.publish(101U, evidence));
  check(mailbox.read(101U, 1U, copy) == SnapshotReadStatus::Fresh);
  check(copy.generation == 1U);
  evidence.supervisor = {true, SupervisorMode::Automatic, true, true};
  check(mailbox.publish(102U, evidence));
  check(mailbox.read(102U, 0U, copy) == SnapshotReadStatus::Fresh);
  check(copy.evidence.supervisor.output_ready && copy.generation == 2U);
}

void testRtcEvidence() {
  CycleSnapshotMailbox mailbox(5U);
  CycleEvidence evidence{};
  evidence.rtc = {true, 1796000000U};
  check(mailbox.publish(100U, evidence));
  CycleSnapshot copy{};
  check(mailbox.read(100U, 0U, copy) == SnapshotReadStatus::Fresh);
  check(copy.evidence.rtc.valid && copy.evidence.rtc.unix_time_s == 1796000000U);
  evidence.rtc = {};
  check(mailbox.publish(101U, evidence));
  check(mailbox.read(101U, 0U, copy) == SnapshotReadStatus::Fresh);
  check(!copy.evidence.rtc.valid && copy.evidence.rtc.unix_time_s == 0U);
  check(mailbox.read(102U, 0U, copy) == SnapshotReadStatus::Stale);
  check(!copy.evidence.rtc.valid);
}

void testConcurrentReaders() {
  CycleSnapshotMailbox mailbox(3U);
  CycleEvidence first{};
  first.process_ran = true;
  first.input.state.measurements.air_temperature_c.value = 1.0F;
  check(mailbox.publish(1U, first));
  std::atomic<bool> done{false};
  std::atomic<unsigned> reads{0U};
  auto reader = [&] {
    do {
      CycleSnapshot copy{};
      check(mailbox.read(1U, 0U, copy) == SnapshotReadStatus::Fresh);
      check(copy.boot_id == 3U);
      check(copy.evidence.input.state.measurements.air_temperature_c.value ==
            static_cast<float>(copy.generation));
      ++reads;
    } while (!done.load());
  };
  std::thread a(reader);
  std::thread b(reader);
  for (unsigned i = 2U; i <= 10000U; ++i) {
    CycleEvidence next{};
    next.process_ran = true;
    next.input.state.measurements.air_temperature_c.value = static_cast<float>(i);
    check(mailbox.publish(1U, next));
  }
  done = true;
  a.join();
  b.join();
  check(reads >= 2U);
}

} // namespace

int main() {
  testFreshnessAndIdentity();
  testCycleEvidenceProjection();
  testSupervisorEvidence();
  testRtcEvidence();
  testConcurrentReaders();
  std::cout << "CycleSnapshot bytes=" << sizeof(CycleSnapshot)
            << "; mailbox bytes=" << sizeof(CycleSnapshotMailbox) << '\n';
}
