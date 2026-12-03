#pragma once

#include "climate/ClimateControlLoop.h"
#include "climate/runtime/admin/MeasurementView.h"

#include <type_traits>

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime::admin {

// First observer slice: control-cycle evidence only, not the complete API.
// Captured values retain their original ages and are never resampled.
struct CycleEvidence {
  bool process_ran = false;
  ::growbox::climate::ClimateLoopResult result{};
  ::growbox::climate::ClimateControllerInput input{};
  ::growbox::climate::ClimatePolicyRequest rule_safe{};
  ::growbox::climate::ClimateExecutionProjection execution{};
};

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
