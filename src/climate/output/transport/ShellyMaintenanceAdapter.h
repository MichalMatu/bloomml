#pragma once

#include "climate/output/transport/AsyncMaintenanceTransport.h"
#include "climate/output/transport/ShellyRpcTransaction.h"

namespace growbox::app::output {

// A bounded, single-flight RPC port. A future implementation must keep all
// network I/O off the control tick. Dispatch authorization expires at the
// given deadline; cancel revokes queued work and may leave an in-flight
// effect uncertain. idle() is true only after the worker has drained.
class ShellyRpcPort {
public:
  virtual ~ShellyRpcPort() = default;
  virtual bool idle() const noexcept = 0;
  virtual bool dispatch(const ShellyRpcRequest& request, std::uint64_t deadline_ms) noexcept = 0;
  virtual bool receive(ShellyRpcResponse& response) noexcept = 0;
  virtual void cancel() noexcept = 0;
};

// One explicitly configured actuator channel. No discovery, routing by IP,
// automatic authority or actual network driver is provided by this adapter.
class ShellyMaintenanceAdapter final : public AsyncMaintenanceTransport {
public:
  ShellyMaintenanceAdapter(ShellyBinding binding, ShellyRpcPort& port) noexcept
      : binding_(binding), port_(port) {}

  bool handles(OutputEndpointId endpoint) const noexcept override {
    // Ownership is immutable, even when the channel is invalid or offline.
    return binding_.endpoint == endpoint;
  }

  bool start(const AsyncMaintenanceRequest& request) noexcept override {
    if (active_ || !port_.idle() || request.deadline_ms <= request.command.due_ms ||
        !rpc_.start(binding_, request.command, request.command.due_ms))
      return false;
    request_ = request;
    active_ = true;
    awaiting_ = false;
    return true;
  }

  bool poll(const AsyncMaintenanceRequest& request, std::uint64_t now_ms,
            AsyncMaintenanceCompletion& completion) noexcept override {
    if (!active_)
      return false;
    if (!sameAsyncRequest(request_, request) || now_ms >= request_.deadline_ms ||
        now_ms < request_.command.due_ms)
      return finish(false, completion);
    rpc_.tick(now_ms);
    if (!rpc_.active())
      return finish(false, completion);
    if (awaiting_) {
      ShellyRpcResponse response{};
      if (!port_.receive(response))
        return false;
      awaiting_ = false;
      if (!rpc_.accept(response, now_ms))
        return finish(false, completion);
      if (!rpc_.active())
        return finish(rpc_.phase() == ShellyRpcPhase::Completed, completion);
      // Dispatch the next phase only on a later owner-authorized poll.
      return false;
    }
    ShellyRpcRequest next{};
    if (!port_.idle() || !rpc_.takeRequest(now_ms, next) ||
        !port_.dispatch(next, request_.deadline_ms))
      return finish(false, completion);
    awaiting_ = true;
    return false;
  }

  void cancel(const AsyncMaintenanceRequest& request) noexcept override {
    if (active_ && sameAsyncRequest(request_, request)) {
      port_.cancel();
      rpc_.cancel();
      awaiting_ = false;
      active_ = false;
    }
  }

  bool writeMayHaveBeenDispatched() const noexcept {
    return rpc_.writeDispatched();
  }

private:
  bool finish(bool ok, AsyncMaintenanceCompletion& completion) noexcept {
    if (!ok) {
      port_.cancel();
      rpc_.cancel();
    }
    awaiting_ = false;
    active_ = false;
    completion = {request_,
                  {ok ? TransportStatus::Completed : TransportStatus::Failed,
                   ok ? TransportError::None : TransportError::IoFailure}};
    return true;
  }

  const ShellyBinding binding_;
  ShellyRpcPort& port_;
  ShellyRpcTransaction rpc_{};
  AsyncMaintenanceRequest request_{};
  bool active_{false};
  bool awaiting_{false};
};

} // namespace growbox::app::output
