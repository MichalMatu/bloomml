#pragma once

#include "climate/runtime/network/ShellyCommissioningTransport.h"
#include "climate/runtime/network/ShellyReadOnlyMailbox.h"
#include "climate/runtime/network/ShellyRpcTokenSequencer.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace growbox::app::climate_io::runtime {

// Explicitly started, firmware-lifetime owner. The first integration must
// allocate it in static storage; there is no stop/restart or destructor
// protocol yet. This class is not instantiated by current firmware.
class ShellyReadOnlyWorker final {
public:
  explicit ShellyReadOnlyWorker(ShellyReadOnlyLocation location) noexcept
      : ShellyReadOnlyWorker(ShellyReadOnlyTargets::single(location)) {}
  explicit ShellyReadOnlyWorker(ShellyReadOnlyTargets targets,
                                ShellyRpcAccess access = ShellyRpcAccess::ReadOnly) noexcept
      : mailbox_(targets, access), http_(targets, access),
        valid_(targets.count == 0U || targets.valid()) {}
  ShellyReadOnlyWorker(const ShellyReadOnlyWorker&) = delete;
  ShellyReadOnlyWorker& operator=(const ShellyReadOnlyWorker&) = delete;

  bool begin() noexcept;
  bool replaceTargets(const ShellyReadOnlyTargets& targets) noexcept {
    if (!mailbox_.replaceTargets(targets))
      return false;
    http_.replaceTargets(targets);
    valid_ = targets.count == 0U || targets.valid();
    return true;
  }
  bool submit(const output::ShellyRpcRequest& request, std::uint64_t deadline_ms) noexcept;
  bool poll(output::ShellyRpcResponse& response,
            ShellyReadOnlyDiagnostic* diagnostic = nullptr) noexcept;
  void cancel() noexcept {
    mailbox_.cancel();
  }
  void cancelAndDiscard() noexcept {
    mailbox_.cancel(true);
  }
  bool idle() const noexcept {
    return mailbox_.idle();
  }

private:
  static void entry(void* context) noexcept;
  static std::uint64_t nowMs() noexcept;
  ShellyReadOnlyMailbox mailbox_;
  ShellyReadOnlyHttp http_;
  bool valid_;
  TaskHandle_t task_{};
};

// The existing single worker implements the RPC port used by the maintenance
// owner. No extra task/buffer, no implicit start or physical authorization.
class ShellyMaintenanceRpcPort final : public output::ShellyRpcPort {
public:
  explicit ShellyMaintenanceRpcPort(ShellyReadOnlyTargets targets) noexcept
      : worker_(targets, ShellyRpcAccess::Maintenance) {}
  bool begin() noexcept {
    if (!begun_)
      begun_ = worker_.begin();
    return begun_;
  }
  bool idle() const noexcept override {
    return begun_ && worker_.idle();
  }
  bool drained() const noexcept override {
    return worker_.idle();
  }
  bool replaceTargets(const ShellyReadOnlyTargets& targets) noexcept {
    return worker_.replaceTargets(targets);
  }
  bool dispatch(const output::ShellyRpcRequest& request,
                std::uint64_t deadline_ms) noexcept override {
    output::ShellyRpcRequest wire{};
    if (!idle() || !tokens_.reserve(request, wire))
      return false;
    if (worker_.submit(wire, deadline_ms))
      return true;
    tokens_.cancel();
    return false;
  }
  bool receive(output::ShellyRpcResponse& response) noexcept override {
    if (!begun_ || !worker_.poll(response))
      return false;
    (void)tokens_.complete(response);
    return true;
  }
  void cancel() noexcept override {
    tokens_.cancel();
    worker_.cancelAndDiscard();
  }

private:
  ShellyReadOnlyWorker worker_;
  ShellyRpcTokenSequencer tokens_{};
  bool begun_ = false;
};

// Firmware-lifetime composition of one explicit worker and adapter.
// No automatic start, device discovery, or output admission.
class ShellyCommissioningOwner final {
public:
  explicit ShellyCommissioningOwner(
      const ShellyCommissioningConfig& config,
      output::ShellyExecutionScope scope = output::ShellyExecutionScope::Maintenance) noexcept
      : port_(config.targets), adapter_(config.bindings(), config.targets.count, port_, scope),
        probe_(config, port_), transport_(adapter_, probe_),
        valid_(config.valid() && adapter_.valid()) {}
  ShellyCommissioningOwner(const ShellyCommissioningOwner&) = delete;
  ShellyCommissioningOwner& operator=(const ShellyCommissioningOwner&) = delete;

  bool begin() noexcept {
    return (valid_ || config().targets.count == 0U) && port_.begin();
  }

  // Serialized runtime owner only, after supervisor/lifecycle quiescence.
  // Reconfigure the SAME worker and port; old wire/logical tokens survive,
  // identity leases do not. This does not grant physical admission.
  bool rebind(const ShellyCommissioningConfig& config) noexcept {
    if ((config.targets.count && !config.valid()) || !port_.drained() || adapter_.active() ||
        probe_.active())
      return false;
    if (!port_.replaceTargets(config.targets))
      return false;
    if (!adapter_.replaceBindings(config.bindings(), config.targets.count) ||
        !probe_.replaceConfig(config)) {
      valid_ = false;
      probe_.revoke();
      (void)port_.replaceTargets({});
      (void)adapter_.replaceBindings({}, 0U);
      return false;
    }
    valid_ = config.valid() && adapter_.valid();
    return true;
  }

  // Serialized maintenance owner only; never start while a command is reserved.
  bool identify(const std::array<std::uint8_t, 4U>& ip, std::uint8_t component, std::uint64_t now,
                WifiReadiness wifi, ShellyReadOnlyLocation& result) noexcept {
    return !adapter_.active() && probe_.identify(ip, component, now, wifi, result);
  }

  bool startProbe(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
                  bool maintenance_idle) noexcept {
    return valid_ && maintenance_idle && !adapter_.active() && probe_.start(endpoint, now, wifi);
  }

  bool startProbePass(std::uint64_t now, WifiReadiness wifi, bool refresh = false) noexcept {
    return valid_ && !adapter_.active() && probe_.startPass(now, wifi, refresh);
  }

  void tickProbe(std::uint64_t now, WifiReadiness wifi) noexcept {
    transport_.observe(now, wifi);
  }

  bool readProbe(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
                 output::ShellySwitchReadback& status) const noexcept {
    return probe_.read(endpoint, now, wifi, status);
  }

  bool readObservation(output::OutputEndpointId endpoint, std::uint64_t now, WifiReadiness wifi,
                       output::ShellySwitchReadback& status,
                       std::uint64_t& observed_ms) const noexcept {
    return probe_.readObservation(endpoint, now, wifi, status, observed_ms);
  }
  bool drained() const noexcept {
    return !adapter_.active() && !probe_.active() && port_.drained();
  }
  bool commandActive() const noexcept {
    return adapter_.active();
  }
  bool probeActive() const noexcept {
    return probe_.active();
  }
  // Stable lifetime even with an empty registry. Actual per-channel
  // admission still depends on adapter bindings and fresh evidence.
  output::AsyncMaintenanceTransport& runtimeTransport() noexcept {
    return transport_;
  }

  void revokeProbe() noexcept {
    probe_.revoke();
  }

  const ShellyCommissioningConfig& config() const noexcept {
    return probe_.config();
  }

  output::AsyncMaintenanceTransport* transport() noexcept {
    return valid_ ? &transport_ : nullptr;
  }

private:
  ShellyMaintenanceRpcPort port_;
  output::ShellyMaintenanceAdapter adapter_;
  ShellyCommissioningProbe probe_;
  ShellyCommissioningTransport transport_;
  bool valid_;
};

} // namespace growbox::app::climate_io::runtime
