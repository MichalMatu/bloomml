#pragma once

#include "climate/runtime/network/ShellyCommissioningProbe.h"

namespace growbox::app::climate_io::runtime {

// One existing serialized maintenance owner. Identity evidence gates both
// reservation and polling, and command readback cannot refresh that lease.
class ShellyCommissioningTransport final : public output::AsyncMaintenanceTransport {
public:
  ShellyCommissioningTransport(output::ShellyMaintenanceAdapter& adapter,
                               ShellyCommissioningProbe& probe) noexcept
      : adapter_(adapter), probe_(probe) {}

  void observe(std::uint64_t now, WifiReadiness wifi) noexcept {
    wifi_ = wifi;
    probe_.tick(now, wifi);
  }

  bool handles(output::OutputEndpointId endpoint) const noexcept override {
    return adapter_.handles(endpoint);
  }

  bool admitsCommissioning(output::OutputEndpointId endpoint) const noexcept override {
    return adapter_.admitsCommissioning(endpoint);
  }

  bool admitsSupervisor(output::OutputEndpointId endpoint) const noexcept override {
    return adapter_.admitsSupervisor(endpoint);
  }

  bool admitsLifecycle(output::OutputEndpointId endpoint) const noexcept override {
    return adapter_.admitsLifecycle(endpoint);
  }

  bool hasFreshEvidence(output::OutputEndpointId endpoint,
                        std::uint64_t now) const noexcept override {
    output::ShellySwitchReadback status{};
    return (adapter_.admitsSupervisor(endpoint) || adapter_.admitsCommissioning(endpoint)) &&
           probe_.read(endpoint, now, wifi_, status);
  }

  bool readOnlyBusy() const noexcept override {
    return probe_.active() && !adapter_.active();
  }
  std::uint64_t transactionBudgetMs() const noexcept override {
    return adapter_.transactionBudgetMs();
  }

  bool start(const output::AsyncMaintenanceRequest& request) noexcept override {
    output::ShellySwitchReadback status{};
    if (!probe_.read(request.command.endpoint, request.command.due_ms, wifi_, status) ||
        !adapter_.start(request))
      return false;
    request_ = request;
    return true;
  }

  bool poll(const output::AsyncMaintenanceRequest& request, std::uint64_t now,
            output::AsyncMaintenanceCompletion& completion) noexcept override {
    if (!adapter_.active())
      return false;
    output::ShellySwitchReadback status{};
    if (!output::sameAsyncRequest(request_, request) ||
        !probe_.read(request_.command.endpoint, now, wifi_, status)) {
      adapter_.cancel(request_);
      completion = {request_, {output::TransportStatus::Failed, output::TransportError::IoFailure}};
    } else if (!adapter_.poll(request, now, completion)) {
      return false;
    }
    probe_.recordRelay(request_.command.endpoint, completion.reported_relay, now, wifi_);
    request_ = {};
    return true;
  }

  void cancel(const output::AsyncMaintenanceRequest& request) noexcept override {
    if (!adapter_.active() || !output::sameAsyncRequest(request_, request))
      return;
    adapter_.cancel(request_);
    probe_.recordRelay(request_.command.endpoint, output::PhysicalOutputState::Unknown,
                       request_.command.due_ms, wifi_);
    request_ = {};
  }

private:
  output::ShellyMaintenanceAdapter& adapter_;
  ShellyCommissioningProbe& probe_;
  output::AsyncMaintenanceRequest request_{};
  WifiReadiness wifi_{};
};

} // namespace growbox::app::climate_io::runtime
