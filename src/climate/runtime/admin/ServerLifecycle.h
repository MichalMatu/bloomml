#pragma once

#include <cstdint>
#include <limits>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class ServerPhase : std::uint8_t { Disabled, Stopped, Starting, Running, Stopping, Failed };
enum class ServerAction : std::uint8_t { None, Start, Stop };

struct ServerOperation {
  ServerAction action = ServerAction::None;
  std::uint64_t token = 0U;
};

// Single server-task owner, not callable from an IP event callback.
// Operations are acknowledged by that same owner. No networking or allocations.
class ServerLifecycle final {
public:
  // The station owner supplies a coherent readiness/generation observation.
  // A generation change invalidates admission even if readiness stayed true
  // between polls. Regressed generations fail closed.
  void observe(bool enabled, bool ip_ready, std::uint32_t station_generation) noexcept {
    if (station_generation < station_generation_) {
      eligible_ = false;
      enabled_ = enabled;
      return;
    }
    const bool changed = station_generation != station_generation_;
    station_generation_ = station_generation;
    const bool next = enabled && ip_ready && station_generation != 0U;
    if (next && (!eligible_ || changed)) {
      eligible_ = true;
      advanceAdmission();
    } else if (!next) {
      eligible_ = false;
    }
    enabled_ = enabled;
  }

  // Explicit re-admission, not an automatic retry timer.
  void retry() noexcept {
    if (failed_ && (eligible_ || possibly_running_) && pending_.action == ServerAction::None)
      advanceAdmission();
  }

  ServerOperation nextOperation() noexcept {
    if (pending_.action != ServerAction::None)
      return {};
    if (possibly_running_) {
      if (!eligible_ || running_admission_ != admission_ || failed_) {
        if (stop_failed_ && stop_attempt_admission_ == admission_)
          return {};
        stop_attempt_admission_ = admission_;
        return begin(ServerAction::Stop);
      }
      return {};
    }
    if (eligible_ && admission_ != 0U && start_attempt_admission_ != admission_) {
      start_attempt_admission_ = admission_;
      return begin(ServerAction::Start);
    }
    return {};
  }

  // A failed start must distinguish proven absence from uncertain partial start.
  // Stop failure always retains possibly-running state until a confirmed stop.
  bool complete(ServerOperation operation, bool success,
                bool start_proven_absent = false) noexcept {
    if (pending_.action == ServerAction::None || operation.action != pending_.action ||
        operation.token != pending_.token)
      return false;
    pending_ = {};
    if (operation.action == ServerAction::Start) {
      possibly_running_ = success || !start_proven_absent;
      running_admission_ = start_attempt_admission_;
      failed_ = !success;
      stop_failed_ = false;
    } else {
      possibly_running_ = !success;
      failed_ = !success;
      stop_failed_ = !success;
    }
    return true;
  }

  bool admitted() const noexcept {
    return eligible_ && possibly_running_ && !failed_ && pending_.action == ServerAction::None &&
           running_admission_ == admission_;
  }

  std::uint64_t admittedService() const noexcept {
    return admitted() ? admission_ : 0U;
  }

  std::uint32_t admittedStationGeneration() const noexcept {
    return admitted() ? station_generation_ : 0U;
  }

  ServerPhase phase() const noexcept {
    if (pending_.action == ServerAction::Start)
      return ServerPhase::Starting;
    if (pending_.action == ServerAction::Stop)
      return ServerPhase::Stopping;
    if (failed_)
      return ServerPhase::Failed;
    if (possibly_running_)
      return ServerPhase::Running;
    return enabled_ ? ServerPhase::Stopped : ServerPhase::Disabled;
  }

private:
  void advanceAdmission() noexcept {
    if (admission_ == std::numeric_limits<std::uint64_t>::max()) {
      eligible_ = false;
      return;
    }
    ++admission_;
  }

  ServerOperation begin(ServerAction action) noexcept {
    if (operation_token_ == std::numeric_limits<std::uint64_t>::max()) {
      failed_ = true;
      return {};
    }
    pending_ = {action, ++operation_token_};
    return pending_;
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
  std::uint64_t operation_token_ = 0U;
  ServerOperation pending_{};
};

enum class HealthRoute : std::uint8_t { Reject, Liveness };

// Exact raw request-target match. A native adapter must not normalize before
// checking, or pass arbitrary paths to a filesystem. No protected routes yet.
constexpr HealthRoute classifyHealthRoute(bool admitted, std::string_view method,
                                          std::string_view target) noexcept {
  return admitted && method == "GET" && target == "/healthz" ? HealthRoute::Liveness
                                                             : HealthRoute::Reject;
}

inline constexpr std::string_view kLivenessBody = "{\"ok\":true}";

} // namespace growbox::app::climate_io::runtime::admin
