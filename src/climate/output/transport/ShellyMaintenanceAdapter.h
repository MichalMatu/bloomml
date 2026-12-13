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

// One shared transaction and RPC port for up to six explicitly bound Shelly
// channels. No automatic authority, discovery or network I/O here.
class ShellyMaintenanceAdapter final : public AsyncMaintenanceTransport {
public:
  static constexpr std::size_t kCapacity = kShellyChannelCapacity;
  using Bindings = std::array<ShellyBinding, kCapacity>;

  ShellyMaintenanceAdapter(ShellyBinding binding, ShellyRpcPort& port) noexcept
      : ShellyMaintenanceAdapter(Bindings{binding}, 1U, port) {}

  ShellyMaintenanceAdapter(Bindings bindings, std::size_t count, ShellyRpcPort& port,
                           ShellyExecutionScope scope = ShellyExecutionScope::Maintenance) noexcept
      : bindings_(bindings), count_(count), port_(port), scope_(scope), valid_(validBindings()) {}

  bool valid() const noexcept {
    return valid_;
  }

  bool handles(OutputEndpointId endpoint) const noexcept override {
    // Ownership is immutable, even when the channel is invalid or offline.
    for (std::size_t i = 0U; i < count_ && i < bindings_.size(); ++i)
      if (bindings_[i].endpoint == endpoint)
        return true;
    return false;
  }

  bool admitsCommissioning(OutputEndpointId endpoint) const noexcept override {
    const auto* binding = find(endpoint);
    return scope_ == ShellyExecutionScope::Maintenance && binding && binding->channel.actuator;
  }

  bool admitsSupervisor(OutputEndpointId endpoint) const noexcept override {
    const auto* binding = find(endpoint);
    return scope_ == ShellyExecutionScope::Supervisor && binding && binding->channel.actuator;
  }

  std::uint64_t transactionBudgetMs() const noexcept override {
    return ShellyRpcTransaction::kTimeoutMs;
  }

  bool start(const AsyncMaintenanceRequest& request) noexcept override {
    const auto* binding = find(request.command.endpoint);
    if (!valid_ || !binding || active_ || !port_.idle() ||
        request.deadline_ms <= request.command.due_ms ||
        !rpc_.start(*binding, request.command, request.command.due_ms, scope_))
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

  bool active() const noexcept {
    return active_;
  }

  bool writeMayHaveBeenDispatched() const noexcept {
    return rpc_.writeDispatched();
  }

private:
  bool validBindings() const noexcept {
    if (count_ == 0U || count_ > bindings_.size())
      return false;
    for (std::size_t i = 0U; i < count_; ++i) {
      const auto& a = bindings_[i];
      if (!isValidOutputEndpoint(a.endpoint) || !validShellyChannel(a.channel))
        return false;
      for (std::size_t j = 0U; j < i; ++j) {
        const auto& b = bindings_[j];
        if (a.endpoint == b.endpoint || sameShellyChannel(a.channel, b.channel) ||
            (a.channel.mac == b.channel.mac && a.channel.generation != b.channel.generation))
          return false;
      }
    }
    return true;
  }

  const ShellyBinding* find(OutputEndpointId endpoint) const noexcept {
    if (!valid_)
      return nullptr;
    for (std::size_t i = 0U; i < count_; ++i)
      if (bindings_[i].endpoint == endpoint)
        return &bindings_[i];
    return nullptr;
  }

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
    if (ok) {
      // Completed requires a matching post-write GetStatus response.
      completion.reported_relay = request_.command.state == BinaryOutputState::On
                                      ? PhysicalOutputState::On
                                      : PhysicalOutputState::Off;
    }
    return true;
  }

  const Bindings bindings_;
  const std::size_t count_;
  ShellyRpcPort& port_;
  const ShellyExecutionScope scope_;
  const bool valid_;
  ShellyRpcTransaction rpc_{};
  AsyncMaintenanceRequest request_{};
  bool active_{false};
  bool awaiting_{false};
};

} // namespace growbox::app::output
