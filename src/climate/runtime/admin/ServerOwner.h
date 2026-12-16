#pragma once

#include "climate/runtime/network/WifiReadinessState.h"
#include <cstdint>
#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif
#include <limits>

namespace growbox::app::climate_io::runtime::admin {

enum class ServerPhase : std::uint8_t { Disabled, Stopped, Starting, Running, Stopping, Failed };

enum class ServerStartResult : std::uint8_t { Started, Absent, Uncertain };

// Called by one dedicated owner, never the control tick or station callback.
// The backend owns its native handle and reports whether a failed start
// definitely left no listener. No backend or listener is constructed here.
class ServerOwner final {
public:
  template <typename EnabledReader, typename ReadinessReader, typename Backend>
  void service(const EnabledReader& enabled, const ReadinessReader& read,
               Backend& backend) noexcept {
    observe(enabled(), read());
    publish();
    if (possibly_running_) {
      if (eligible_ && running_admission_ == admission_ && !failed_)
        return;
      if (stop_failed_ && stop_attempt_admission_ == admission_)
        return;
      stop_attempt_admission_ = admission_;
      revoke();
      const bool stopped = backend.stop();
      possibly_running_ = failed_ = stop_failed_ = !stopped;
    } else {
      if (!eligible_ || admission_ == 0U || start_attempt_admission_ == admission_)
        return;
      start_attempt_admission_ = running_admission_ = admission_;
      revoke();
      const auto outcome = backend.start();
      possibly_running_ = outcome != ServerStartResult::Absent;
      failed_ = outcome != ServerStartResult::Started;
      stop_failed_ = false;
    }
    // Native operations are synchronous on this owner. Re-observe readiness
    // before admitting a listener; no asynchronous operation token is needed.
    observe(enabled(), read());
    publish();
  }

  void retry() noexcept {
    revoke();
    if (failed_ && (eligible_ || possibly_running_))
      advanceAdmission();
  }

  ServerPhase phase() const noexcept {
    if (failed_)
      return ServerPhase::Failed;
    if (possibly_running_)
      return ServerPhase::Running;
    return enabled_ ? ServerPhase::Stopped : ServerPhase::Disabled;
  }

  template <typename ReadinessReader>
  std::uint64_t admission(const ReadinessReader& read_readiness) const noexcept {
    const auto before = snapshot();
    if (before.service == 0U)
      return 0U;
    const WifiReadiness station = read_readiness();
    const auto after = snapshot();
    if (!station.ready || station.generation != before.station || after.service != before.service ||
        after.station != before.station)
      return 0U;
    return before.service;
  }

private:
  void advanceAdmission() noexcept {
    if (admission_ == std::numeric_limits<std::uint64_t>::max()) {
      eligible_ = false;
      return;
    }
    ++admission_;
  }

  void observe(bool enabled, WifiReadiness station) noexcept {
    enabled_ = enabled;
    if (station.generation < station_generation_) {
      eligible_ = false;
      return;
    }
    const bool changed = station.generation != station_generation_;
    station_generation_ = station.generation;
    const bool next = enabled && station.ready && station.generation != 0U;
    if (next && (!eligible_ || changed)) {
      eligible_ = true;
      advanceAdmission();
    } else if (!next) {
      eligible_ = false;
    }
  }

  void publish() noexcept {
    if (eligible_ && possibly_running_ && !failed_ && running_admission_ == admission_)
      setGrant(admission_, station_generation_);
    else
      revoke();
  }

  bool enabled_ = false;
  bool eligible_ = false;
  bool possibly_running_ = false;
  bool failed_ = false;
  bool stop_failed_ = false;
  std::uint32_t station_generation_ = 0U;
  std::uint64_t admission_ = 0U;
  std::uint64_t running_admission_ = 0U;
  std::uint64_t start_attempt_admission_ = 0U;
  std::uint64_t stop_attempt_admission_ = 0U;
  struct Grant {
    std::uint64_t service{};
    std::uint32_t station{};
  };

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

  Grant snapshot() const noexcept {
    Guard guard(lock_);
    return grant_;
  }

  Grant grant_{};
  void setGrant(std::uint64_t service, std::uint32_t station) noexcept {
    Guard guard(lock_);
    grant_ = {service, station};
  }
  void revoke() noexcept {
    setGrant(0U, 0U);
  }
};

} // namespace growbox::app::climate_io::runtime::admin
