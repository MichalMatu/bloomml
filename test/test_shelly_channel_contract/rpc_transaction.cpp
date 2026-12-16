#include "climate/output/transport/ShellyRpcTransaction.h"

#include <cassert>

namespace o = growbox::app::output;

void testShellyRpcTransaction() {
  using Phase = o::ShellyRpcPhase;
  using Method = o::ShellyRpcMethod;
  o::ShellyBinding binding{1U, {{2U, 2U, 3U, 4U, 5U, 6U}, 4U, 3U, true}};
  o::OutputCommand cmd{};
  cmd.endpoint = 1U;
  cmd.state = o::BinaryOutputState::On;
  cmd.source = o::OutputSource::Maintenance;
  cmd.reason = o::OutputReason::MaintenanceRequest;
  o::ShellyRpcTransaction rpc;
  o::ShellyRpcRequest req{};
  const auto step = [&](Method method, std::uint64_t now, bool on = false, bool ok = true) {
    assert(rpc.takeRequest(now, req) && req.method == method);
    assert(req.target.component == 3U);
    o::ShellyRpcRequest duplicate{};
    assert(!rpc.takeRequest(now, duplicate));
    auto response = o::ShellyRpcResponse{
        req.token, method, ok, binding.channel, {binding.channel, true, on, true, 1.0F}};
    auto stale = response;
    --stale.token;
    assert(!rpc.accept(stale, now));
    assert(rpc.accept(response, now));
    assert(!rpc.accept(response, now));
  };
  assert(rpc.start(binding, cmd, 100U));
  assert(!rpc.start(binding, cmd, 100U));
  step(Method::GetDeviceInfo, 101U);
  step(Method::GetStatus, 102U);
  assert(!rpc.writeDispatched());
  step(Method::Set, 103U);
  assert(req.on && rpc.writeDispatched() && rpc.phase() == Phase::AfterStatus);
  step(Method::GetStatus, 104U, true);
  assert(rpc.phase() == Phase::Completed && !rpc.active());
  assert(!rpc.takeRequest(105U, req));

  // Failed identity cannot lead to a write.
  assert(rpc.start(binding, cmd, 200U));
  assert(rpc.takeRequest(201U, req));
  auto wrong = binding.channel;
  wrong.mac[5] = 9U;
  assert(rpc.accept({req.token, req.method, true, wrong, {}}, 202U));
  assert(rpc.phase() == Phase::Failed && !rpc.writeDispatched());

  // A write dispatched before a lost reply is uncertain, not retried.
  assert(rpc.start(binding, cmd, 300U));
  step(Method::GetDeviceInfo, 301U);
  step(Method::GetStatus, 302U);
  assert(rpc.takeRequest(303U, req) && req.method == Method::Set);
  const auto expiry = 300U + o::ShellyRpcTransaction::kTimeoutMs;
  rpc.tick(expiry);
  assert(rpc.phase() == Phase::TimedOut && rpc.writeDispatched());
  assert(!rpc.accept({req.token, req.method, true, binding.channel, {}}, expiry + 1U));
  assert(!rpc.takeRequest(expiry + 2U, req));

  // A failed post-write readback is not a successful command.
  assert(rpc.start(binding, cmd, 6000U));
  step(Method::GetDeviceInfo, 6001U);
  step(Method::GetStatus, 6002U);
  step(Method::Set, 6003U);
  step(Method::GetStatus, 6004U, false);
  assert(rpc.phase() == Phase::Failed && rpc.writeDispatched());

  // Meter-only and normal automatic requests are not admitted by this Lab contract.
  binding.channel.actuator = false;
  assert(!rpc.start(binding, cmd, 7000U));
  binding.channel.actuator = true;
  cmd.source = o::OutputSource::Climate;
  assert(!rpc.start(binding, cmd, 7000U));
  cmd.source = o::OutputSource::Lifecycle;
  cmd.reason = o::OutputReason::LifecyclePolicy;
  cmd.state = o::BinaryOutputState::Off;
  assert(!rpc.start(binding, cmd, 7100U));
  assert(rpc.start(binding, cmd, 7100U, o::ShellyExecutionScope::Supervisor));
  step(Method::GetDeviceInfo, 7101U);
  // A verified relay already ON must accept a supervisor-owned OFF command.
  step(Method::GetStatus, 7102U, true);
  step(Method::Set, 7103U);
  assert(!req.on);
  step(Method::GetStatus, 7104U, false);
  assert(rpc.phase() == Phase::Completed);
}
