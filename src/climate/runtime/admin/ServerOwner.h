#pragma once

#include "climate/runtime/admin/HealthRequestGate.h"

namespace growbox::app::climate_io::runtime::admin {

enum class ServerStartResult : std::uint8_t { Started, Absent, Uncertain };

// Called by one dedicated owner, never the control tick or station callback.
// The backend owns its native handle and reports whether a failed start
// definitely left no listener. No backend or listener is constructed here.
class ServerOwner final {
public:
  explicit ServerOwner(HealthRequestGate::EnabledReader enabled = nullptr) noexcept
      : gate_(enabled) {}
  ServerOwner(HealthRequestGate::ContextReader enabled, const void* context) noexcept
      : gate_(enabled, context) {}

  template <typename EnabledReader, typename ReadinessReader, typename Backend>
  void service(const EnabledReader& enabled, const ReadinessReader& read,
               Backend& backend) noexcept {
    observe(enabled(), read());
    gate_.publish(lifecycle_);
    const auto operation = lifecycle_.nextOperation();
    if (operation.action == ServerAction::None)
      return;

    gate_.revoke();
    if (operation.action == ServerAction::Start) {
      const auto outcome = backend.start();
      lifecycle_.complete(operation, outcome == ServerStartResult::Started,
                          outcome == ServerStartResult::Absent);
    } else {
      lifecycle_.complete(operation, backend.stop());
    }

    // Recheck after potentially blocking native work. Never publish admission
    // using the network/enable observation from before that work.
    observe(enabled(), read());
    gate_.publish(lifecycle_);
  }

  void retry() noexcept {
    gate_.revoke();
    lifecycle_.retry();
  }

  ServerPhase phase() const noexcept {
    return lifecycle_.phase();
  }

  const HealthRequestGate& healthGate() const noexcept {
    return gate_;
  }

private:
  void observe(bool enabled, WifiReadiness station) noexcept {
    lifecycle_.observe(enabled, station.ready, station.generation);
  }

  ServerLifecycle lifecycle_{};
  HealthRequestGate gate_{};
};

} // namespace growbox::app::climate_io::runtime::admin
