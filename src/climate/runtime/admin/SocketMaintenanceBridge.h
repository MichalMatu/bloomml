#pragma once

#include "climate/output/control/OutputMaintenanceControl.h"
#include "climate/runtime/admin/SocketApi.h"
#include "climate/runtime/admin/SocketHttpMailbox.h"

namespace growbox::app::climate_io::runtime::admin {

// Called on the existing serialized owner immediately before and after its
// maintenance tick. No extra task, transport, tick or automatic admission.
class SocketMaintenanceBridge final {
public:
  SocketMaintenanceBridge(SocketApi& api, output::OutputMaintenanceControl& owner) noexcept
      : api_(api), owner_(owner) {}

  // The caller supplies live service admission and endpoint evidence; a
  // configured transport binding alone is not device readiness.
  template <typename Ready>
  void refreshReadiness(std::uint64_t epoch, const Ready& ready) noexcept {
    if (epoch != epoch_) {
      api_.revokeAll();
      epoch_ = epoch;
    }
    api_.refreshReadiness([&](auto endpoint, auto transport) {
      return epoch != 0U && (sequence_ != 0U || !owner_.transitionActive()) &&
             owner_.socketTransportReady(endpoint, transport == SocketTransport::Shelly) &&
             ready(endpoint, transport);
    });
  }

  // One owner cycle: service HTTP at most once and recheck session before
  // taking/resuming a command. Caller still performs exactly one owner tick.
  template <typename ReadEpoch, typename Ready>
  void serviceBeforeTick(SocketHttpMailbox& http, std::uint64_t now, const ReadEpoch& read_epoch,
                         const Ready& ready) noexcept {
    serviceBeforeTick(http, now, read_epoch, ready, [] {});
  }

  template <typename ReadEpoch, typename Ready, typename Project>
  void serviceBeforeTick(SocketHttpMailbox& http, std::uint64_t now, const ReadEpoch& read_epoch,
                         const Ready& ready, const Project& project) noexcept {
    const auto epoch = read_epoch();
    refreshReadiness(epoch, ready);
    project();
    (void)http.service(api_, epoch, now);
    refreshReadiness(read_epoch(), ready);
    beforeTick(now);
  }

  template <typename ReadEpoch, typename Ready>
  void serviceAfterTick(const ReadEpoch& read_epoch, const Ready& ready) noexcept {
    refreshReadiness(read_epoch(), ready);
    afterTick();
  }

  bool idle() const noexcept {
    return sequence_ == 0U && !owner_.transitionActive() &&
           owner_.mode() == output::SupervisorMode::MaintenanceLocked;
  }

  // Read-only probing may run in the isolated boot before maintenance entry.
  // Never enter maintenance merely to acquire readback.
  bool probeIdle() const noexcept {
    return owner_.valid() && owner_.maintenanceOnly() && sequence_ == 0U &&
           !owner_.transitionActive() &&
           (owner_.mode() == output::SupervisorMode::BootLocked ||
            owner_.mode() == output::SupervisorMode::MaintenanceLocked);
  }

  void beforeTick(std::uint64_t now) noexcept {
    if (owner_.mode() != output::SupervisorMode::MaintenanceLocked)
      api_.revokeAll();
    if (sequence_ != 0U) {
      if (!api_.authorized(request_))
        (void)owner_.cancelRawRequest(sequence_);
      return;
    }
    if (!api_.take(request_))
      return;
    if (!api_.authorized(request_) ||
        !owner_.requestSocketRaw(request_.endpoint, request_.state,
                                 request_.transport == SocketTransport::Shelly, now)) {
      (void)api_.complete(request_, false);
      request_ = {};
      return;
    }
    sequence_ = owner_.report().raw_command.sequence;
  }

  void afterTick() noexcept {
    if (owner_.mode() != output::SupervisorMode::MaintenanceLocked)
      api_.revokeAll();
    if (sequence_ == 0U)
      return;
    const auto report = owner_.report();
    const bool match = report.raw_command.sequence == sequence_ &&
                       report.raw_command.endpoint == request_.endpoint &&
                       report.raw_command.state == request_.state;
    if (match && report.raw_pending)
      return;
    const bool success = match && api_.authorized(request_) && report.has_raw_result &&
                         report.status == output::OutputMaintenanceStatus::Ready &&
                         report.mode == output::SupervisorMode::MaintenanceLocked &&
                         report.raw_transport.status == output::TransportStatus::Completed &&
                         report.raw_transport.error == output::TransportError::None;
    const auto signal = success && request_.transport == SocketTransport::Rf433
                            ? SocketSignal::Sent
                            : SocketSignal::None;
    (void)api_.complete(request_, success, report.reported_relay, signal);
    sequence_ = 0U;
    request_ = {};
  }

private:
  SocketApi& api_;
  output::OutputMaintenanceControl& owner_;
  SocketRequest request_{};
  std::uint64_t sequence_{};
  std::uint64_t epoch_{};
};

} // namespace growbox::app::climate_io::runtime::admin
