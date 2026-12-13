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
  virtual bool drained() const noexcept {
    return idle();
  }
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
      : bindings_(bindings), count_(count), port_(port), scope_(scope),
        valid_(validBindings(bindings_, count_)) {}

  bool valid() const noexcept {
    return valid_;
  }

  bool replaceBindings(const Bindings& bindings, std::size_t count) noexcept {
    if (active_ || !port_.drained() || (count && !validBindings(bindings, count)))
      return false;
    bindings_ = count ? bindings : Bindings{};
    count_ = count;
    valid_ = count != 0U;
    request_ = {};
    awaiting_ = false;
    return true;
  }

  bool handles(OutputEndpointId endpoint) const noexcept override {
    // Ownership changes only after the serialized owner drains and rebinds.
    for (std::size_t i = 0U; i < count_ && i < bindings_.size(); ++i)
      if (bindings_[i].endpoint == endpoint)
        return true;
    return false;
  }

  bool admitsCommissioning(OutputEndpointId endpoint) const noexcept override {
    const auto* binding = find(endpoint);
    return scope_ == ShellyExecutionScope::Maintenance && binding && binding->channel.actuator &&
           !quarantined(binding->channel);
  }

  bool admitsSupervisor(OutputEndpointId endpoint) const noexcept override {
    const auto* binding = find(endpoint);
    return scope_ == ShellyExecutionScope::Supervisor && binding && binding->channel.actuator &&
           !quarantined(binding->channel);
  }

  bool admitsLifecycle(OutputEndpointId endpoint) const noexcept override {
    return admitsSupervisor(endpoint);
  }

  std::uint64_t transactionBudgetMs() const noexcept override {
    return ShellyRpcTransaction::kTimeoutMs;
  }

  bool start(const AsyncMaintenanceRequest& request) noexcept override {
    const auto* binding = find(request.command.endpoint);
    if (!valid_ || !binding || quarantined(binding->channel) || active_ || !port_.idle() ||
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
      quarantineUncertainWrite();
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
  static bool validBindings(const Bindings& bindings, std::size_t count) noexcept {
    if (count == 0U || count > bindings.size())
      return false;
    for (std::size_t i = 0U; i < count; ++i) {
      const auto& a = bindings[i];
      if (!isValidOutputEndpoint(a.endpoint) || !validShellyChannel(a.channel))
        return false;
      for (std::size_t j = 0U; j < i; ++j) {
        const auto& b = bindings[j];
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

  bool quarantined(const ShellyChannel& channel) const noexcept {
    if (quarantine_overflow_)
      return true;
    for (std::size_t i = 0U; i < quarantine_count_; ++i)
      if (sameShellyChannel(quarantine_[i], channel))
        return true;
    return false;
  }

  // This is the single transport instance shared by supervisor/lifecycle.
  // Never clear a possibly dispatched write by rebinding or changing roles.
  // A different physical channel remains independent. No automatic recovery.
  void quarantineUncertainWrite() noexcept {
    if (!rpc_.writeDispatched())
      return;
    const auto* binding = find(request_.command.endpoint);
    if (!binding) {
      quarantine_overflow_ = true;
      return;
    }
    if (quarantined(binding->channel))
      return;
    if (quarantine_count_ == quarantine_.size()) {
      quarantine_overflow_ = true;
      return;
    }
    quarantine_[quarantine_count_++] = binding->channel;
  }

  bool finish(bool ok, AsyncMaintenanceCompletion& completion) noexcept {
    if (!ok) {
      quarantineUncertainWrite();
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

  Bindings bindings_;
  std::size_t count_;
  ShellyRpcPort& port_;
  const ShellyExecutionScope scope_;
  bool valid_;
  ShellyRpcTransaction rpc_{};
  AsyncMaintenanceRequest request_{};
  bool active_{false};
  bool awaiting_{false};
  std::array<ShellyChannel, kCapacity> quarantine_{};
  std::size_t quarantine_count_{};
  bool quarantine_overflow_{};
};

} // namespace growbox::app::output
