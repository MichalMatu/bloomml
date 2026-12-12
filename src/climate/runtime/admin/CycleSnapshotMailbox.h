#pragma once

#include "climate/ClimateControlLoop.h"
#include "climate/application/ClimateInputContracts.h"
#include "climate/output/OutputTypes.h"
#include "climate/runtime/admin/HealthEvidence.h"
#include "climate/runtime/admin/MeasurementView.h"
#include "climate/runtime/admin/OutputHistory.h"

#include <type_traits>

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime::admin {

// First observer slice: control-cycle evidence only, not the complete API.
// Captured values retain their original ages and are never resampled.
struct SupervisorEvidence {
  bool available = false;
  output::SupervisorMode mode = output::SupervisorMode::BootLocked;
  bool transport_available = false;
  bool output_ready = false;
};

struct CycleEvidence {
  bool process_ran = false;
  ::growbox::climate::ClimateLoopResult result{};
  ::growbox::climate::ClimateControllerInput input{};
  ::growbox::climate::ClimatePolicyRequest rule_safe{};
  ::growbox::climate::ClimateGoalDiagnostics rule_goals{};
  ::growbox::climate::ClimateGoalDiagnostics ml_goals{};
  ::growbox::climate::ClimateExecutionProjection execution{};
  ::growbox::climate::ClimatePolicyMode mode = ::growbox::climate::ClimatePolicyMode::Rule;
  bool ml_evaluated = false;
  bool authoritative_ml = false;
  ::growbox::climate::ClimatePolicyRequest ml_safe{};
  std::uint32_t arbitration_interventions = 0U;
  std::uint32_t safety_interventions = 0U;
  SupervisorEvidence supervisor{};
  OutputHistory outputs{};
  HealthEvidence health{};
  // Same schedule-clock evidence, never a new read or operator admission.
  ClimateWallClockSnapshot rtc{};
  // Read-only local HTTP diagnostic, absent in other profiles.
  bool local_clock_visible = false;
  std::uint64_t last_ntp_sync_unix_s = 0U;
};

// Project only evidence from this cycle. Failed or diagnostic-only execution
// cannot be interpreted as confirmed physical output.
inline CycleEvidence
makeCycleEvidence(const ::growbox::climate::ClimateStepObservation& step,
                  const ::growbox::climate::ClimateLoopResult& result,
                  const ::growbox::climate::ClimateRuntimeDecision& decision) noexcept {
  CycleEvidence evidence{};
  evidence.process_ran = step.process_ran;
  evidence.result = result;
  if (!step.process_ran)
    return evidence;
  evidence.input = step.input;
  evidence.rule_safe = decision.rule.safe;
  evidence.rule_goals = decision.rule_goals;
  evidence.mode = decision.mode;
  evidence.ml_evaluated = decision.ml_evaluated;
  evidence.authoritative_ml = decision.authoritative_ml;
  if (decision.ml_evaluated) {
    evidence.ml_safe = decision.ml.safe;
    evidence.ml_goals = decision.ml_goals;
  }
  evidence.arbitration_interventions = decision.rule.arbitration_interventions;
  evidence.safety_interventions = decision.rule.safety_interventions;
  if (result.command_applied &&
      (result.io_status == ::growbox::climate::ClimateLoopIoStatus::Ok ||
       result.io_status == ::growbox::climate::ClimateLoopIoStatus::InputUnavailable))
    evidence.execution = decision.execution;
  return evidence;
}

struct CycleSnapshot {
  std::uint64_t boot_id = 0U;
  std::uint64_t generation = 0U;
  std::uint64_t captured_ms = 0U;
  CycleEvidence evidence{};
};

static_assert(std::is_trivially_copyable_v<CycleSnapshot>);

enum class SnapshotReadStatus : std::uint8_t { Unavailable, Fresh, Stale };

// One producer and task-context readers. Fixed storage; no callbacks,
// serialization, allocations or I/O while the guard is held.
class CycleSnapshotMailbox final {
public:
  explicit CycleSnapshotMailbox(std::uint64_t boot_id) noexcept : boot_id_(boot_id) {}
  CycleSnapshotMailbox(const CycleSnapshotMailbox&) = delete;
  CycleSnapshotMailbox& operator=(const CycleSnapshotMailbox&) = delete;

  bool publish(std::uint64_t captured_ms, const CycleEvidence& evidence) noexcept {
    if (boot_id_ == 0U || captured_ms > kMaxWireInteger ||
        (!evidence.process_ran && evidence.result.input_sampled) ||
        (evidence.supervisor.available && evidence.supervisor.output_ready &&
         !evidence.supervisor.transport_available) ||
        (evidence.result.fail_safe_applied && !evidence.result.fail_safe_attempted))
      return false;
    Guard guard(lock_);
    if (snapshot_.generation == kMaxWireInteger ||
        (snapshot_.generation != 0U && captured_ms < snapshot_.captured_ms))
      return false;
    snapshot_ = {boot_id_, snapshot_.generation + 1U, captured_ms, evidence};
    return true;
  }

  SnapshotReadStatus read(std::uint64_t now_ms, std::uint64_t max_age_ms,
                          CycleSnapshot& output) const noexcept {
    output = {};
    if (now_ms > kMaxWireInteger || max_age_ms > kMaxWireInteger)
      return SnapshotReadStatus::Unavailable;
    CycleSnapshot copy{};
    {
      Guard guard(lock_);
      copy = snapshot_;
    }
    if (copy.generation == 0U || now_ms < copy.captured_ms)
      return SnapshotReadStatus::Unavailable;
    if (now_ms - copy.captured_ms > max_age_ms)
      return SnapshotReadStatus::Stale;
    output = copy;
    return SnapshotReadStatus::Fresh;
  }

private:
#ifdef ESP_PLATFORM
  using Lock = portMUX_TYPE;
  class Guard final {
  public:
    explicit Guard(Lock& lock) noexcept : lock_(lock) {
      portENTER_CRITICAL(&lock_);
    }
    ~Guard() {
      portEXIT_CRITICAL(&lock_);
    }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

  private:
    Lock& lock_;
  };
  mutable Lock lock_ = portMUX_INITIALIZER_UNLOCKED;
#else
  using Lock = std::mutex;
  using Guard = std::lock_guard<Lock>;
  mutable Lock lock_;
#endif
  const std::uint64_t boot_id_;
  CycleSnapshot snapshot_{};
};

} // namespace growbox::app::climate_io::runtime::admin
