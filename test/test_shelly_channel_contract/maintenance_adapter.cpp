#include "climate/output/transport/ShellyMaintenanceAdapter.h"
#include "climate/runtime/network/ShellyCommissioningTransport.h"
#include "climate/runtime/network/ShellyRpcTokenSequencer.h"

#include <cassert>

namespace o = growbox::app::output;

namespace {
class FakePort final : public o::ShellyRpcPort {
public:
  bool idle() const noexcept override {
    return !busy;
  }
  bool dispatch(const o::ShellyRpcRequest& request, std::uint64_t deadline) noexcept override {
    if (busy)
      return false;
    last = request;
    assert(deadline == expected_deadline);
    ++dispatches;
    if (request.method == o::ShellyRpcMethod::Set)
      ++writes;
    busy = true;
    return true;
  }
  bool receive(o::ShellyRpcResponse& response) noexcept override {
    if (!busy || !ready)
      return false;
    response = {
        last.token, last.method, true, last.target, {last.target, true, reported_on, true, 2.0F}};
    if (wrong_token)
      ++response.token;
    ready = false;
    busy = false;
    return true;
  }
  void cancel() noexcept override {
    ++cancels;
    busy = false;
    ready = false;
  }
  std::uint64_t expected_deadline = 5100U;
  o::ShellyRpcRequest last{};
  bool busy{}, ready{}, reported_on{}, wrong_token{};
  unsigned dispatches{}, writes{}, cancels{};
};
} // namespace

void testShellyMaintenanceAdapter() {
  using Method = o::ShellyRpcMethod;
  {
    growbox::app::climate_io::runtime::ShellyRpcTokenSequencer tokens;
    o::ShellyRpcRequest logical{}, wire{}, other{};
    logical.token = 7U;
    logical.method = Method::GetDeviceInfo;
    assert(tokens.reserve(logical, wire) && wire.token == 1U);
    assert(!tokens.reserve(logical, other));
    o::ShellyRpcResponse response{};
    response.token = wire.token;
    response.method = wire.method;
    assert(tokens.complete(response) && response.token == logical.token);
    // A second logical producer can begin with its own token 1.
    logical.token = 1U;
    logical.method = Method::GetStatus;
    assert(tokens.reserve(logical, wire) && wire.token == 2U);
    tokens.cancel();
    assert(tokens.reserve(logical, wire) && wire.token == 3U);
    response.token = 2U;
    response.method = wire.method;
    assert(!tokens.complete(response) && response.token == 0U);
    assert(tokens.reserve(logical, wire) && wire.token == 4U);
    response.token = wire.token;
    response.method = Method::Set;
    assert(!tokens.complete(response));
    assert(tokens.reserve(logical, wire) && wire.token == 5U);
    response.token = wire.token;
    response.method = wire.method;
    assert(tokens.complete(response) && response.token == logical.token);
  }
  o::ShellyBinding binding{1U, {{2U, 2U, 3U, 4U, 5U, 6U}, 4U, 3U, true}};
  o::AsyncMaintenanceRequest req{};
  req.command = {1U,
                 o::BinaryOutputState::On,
                 o::OutputSource::Maintenance,
                 o::OutputReason::MaintenanceRequest,
                 1U,
                 100U};
  req.lifecycle_generation = 5U;
  req.deadline_ms = 5100U;
  FakePort port;
  o::ShellyMaintenanceAdapter adapter(binding, port);
  o::AsyncMaintenanceCompletion result{};
  assert(adapter.handles(1U) && !adapter.handles(2U));
  assert(adapter.admitsCommissioning(1U) && !adapter.admitsCommissioning(2U));
  assert(adapter.start(req) && port.dispatches == 0U);
  assert(!adapter.start(req));
  assert(!adapter.poll(req, 101U, result) && port.last.method == Method::GetDeviceInfo);
  assert(!adapter.poll(req, 102U, result) && port.dispatches == 1U);
  port.ready = true;
  assert(!adapter.poll(req, 103U, result) && port.dispatches == 1U);
  assert(!adapter.poll(req, 104U, result) && port.last.method == Method::GetStatus);
  port.ready = true;
  assert(!adapter.poll(req, 105U, result) && port.writes == 0U);
  assert(!adapter.poll(req, 106U, result) && port.last.method == Method::Set && port.writes == 1U);
  assert(adapter.writeMayHaveBeenDispatched());
  port.ready = true;
  assert(!adapter.poll(req, 107U, result) && port.dispatches == 3U);
  assert(!adapter.poll(req, 108U, result) && port.last.method == Method::GetStatus);
  port.ready = true;
  port.reported_on = true;
  assert(adapter.poll(req, 109U, result));
  assert(o::sameAsyncRequest(req, result.request) &&
         result.result.status == o::TransportStatus::Completed);
  assert(result.reported_relay == o::PhysicalOutputState::On);
  assert(!adapter.poll(req, 110U, result) && port.writes == 1U);

  FakePort cancelled;
  o::ShellyMaintenanceAdapter second(binding, cancelled);
  assert(second.start(req));
  assert(!second.poll(req, 101U, result));
  cancelled.ready = true;
  assert(!second.poll(req, 102U, result));
  second.cancel(req);
  assert(!second.poll(req, 103U, result) && cancelled.writes == 0U && cancelled.cancels == 1U);

  FakePort stale;
  o::ShellyMaintenanceAdapter third(binding, stale);
  assert(third.start(req));
  assert(!third.poll(req, 101U, result));
  stale.ready = true;
  stale.wrong_token = true;
  assert(third.poll(req, 102U, result) && result.result.status == o::TransportStatus::Failed);
  assert(stale.writes == 0U && stale.cancels == 1U);
  assert(result.reported_relay == o::PhysicalOutputState::Unknown);

  FakePort expired;
  o::ShellyMaintenanceAdapter fourth(binding, expired);
  assert(fourth.start(req));
  assert(fourth.poll(req, 5100U, result) && result.result.status == o::TransportStatus::Failed);
  assert(expired.dispatches == 0U);

  // Characterize the nominal one-second runtime cadence. Even with an
  // immediately available response, the four-phase transaction times out
  // after Set was dispatched, before independent readback.
  FakePort slow;
  o::ShellyMaintenanceAdapter paced(binding, slow);
  assert(paced.start(req));
  for (std::uint64_t now = 100U; now < 5100U; now += 1000U) {
    slow.ready = true;
    assert(!paced.poll(req, now, result));
  }
  assert(slow.writes == 1U && paced.writeMayHaveBeenDispatched());
  assert(paced.poll(req, 5100U, result));
  assert(result.result.status == o::TransportStatus::Failed && slow.dispatches == 3U);
  assert(!paced.admitsCommissioning(binding.endpoint) && !paced.start(req));
  auto remapped = binding;
  remapped.endpoint = 91U;
  assert(paced.replaceBindings(o::ShellyMaintenanceAdapter::Bindings{remapped}, 1U));
  auto remapped_request = req;
  remapped_request.command.endpoint = remapped.endpoint;
  assert(!paced.admitsCommissioning(remapped.endpoint) && !paced.start(remapped_request));
  remapped.channel.component = 2U;
  assert(paced.replaceBindings(o::ShellyMaintenanceAdapter::Bindings{remapped}, 1U));
  assert(paced.admitsCommissioning(remapped.endpoint) && paced.start(remapped_request));
  paced.cancel(remapped_request);

  // The actual owner first polls after reservation. Keep separate safety-
  // authorized polls and tolerate nominal cycle jitter without retrying Set.
  FakePort nominal;
  o::ShellyMaintenanceAdapter timed(binding, nominal);
  auto paced_req = req;
  paced_req.deadline_ms = req.command.due_ms + timed.transactionBudgetMs();
  nominal.expected_deadline = paced_req.deadline_ms;
  assert(timed.start(paced_req));
  for (std::uint64_t step = 1U; step <= 8U; ++step) {
    nominal.ready = true;
    nominal.reported_on = true;
    const bool done = timed.poll(paced_req, 100U + step * 1100U, result);
    assert(done == (step == 8U));
  }
  assert(result.result.status == o::TransportStatus::Completed);
  assert(nominal.writes == 1U && nominal.dispatches == 4U);

  binding.channel.actuator = false;
  o::ShellyMaintenanceAdapter meter(binding, expired);
  assert(meter.handles(1U) && !meter.start(req));
  assert(!meter.admitsCommissioning(1U));

  // One transaction/port across four strip channels and two Gen3 plugs.
  o::ShellyMaintenanceAdapter::Bindings bindings{};
  for (std::size_t i = 0U; i < bindings.size(); ++i) {
    auto channel = binding.channel;
    channel.actuator = true;
    channel.component = static_cast<std::uint8_t>(i < 4U ? i : 0U);
    if (i >= 4U) {
      channel.generation = 3U;
      channel.mac[5] = static_cast<std::uint8_t>(10U + i);
    }
    bindings[i] = {static_cast<o::OutputEndpointId>(i + 10U), channel};
  }
  namespace r = growbox::app::climate_io::runtime;
  r::ShellyCommissioningConfig config{};
  config.targets.count = bindings.size();
  for (std::size_t i = 0U; i < bindings.size(); ++i) {
    config.endpoints[i] = bindings[i].endpoint;
    config.targets.locations[i].channel = bindings[i].channel;
    config.targets.locations[i].ipv4 = {192U, 168U, 1U,
                                        static_cast<std::uint8_t>(i < 4U ? 10U : 10U + i)};
  }
  assert(config.valid());
  const auto mapped = config.bindings();
  for (std::size_t i = 0U; i < mapped.size(); ++i) {
    assert(mapped[i].endpoint == bindings[i].endpoint);
    assert(o::sameShellyChannel(mapped[i].channel, bindings[i].channel));
    assert(mapped[i].channel.actuator == bindings[i].channel.actuator);
  }
  auto duplicate_config = config;
  duplicate_config.endpoints[1] = duplicate_config.endpoints[0];
  assert(!duplicate_config.valid());
  assert(duplicate_config.bindings()[0].endpoint == o::kInvalidOutputEndpoint);
  duplicate_config = config;
  duplicate_config.targets.locations[1].ipv4[3]++;
  assert(!duplicate_config.valid());

  FakePort probe_port;
  probe_port.expected_deadline = 10100U;
  r::ShellyCommissioningProbe probe(config, probe_port);
  const r::WifiReadiness wifi{true, 1U};
  o::ShellySwitchReadback observed{};
  assert(!probe.read(config.endpoints[0], 100U, wifi, observed));
  assert(probe.start(config.endpoints[0], 100U, wifi));
  assert(!probe.start(config.endpoints[1], 100U, wifi));
  probe_port.ready = true;
  probe.tick(101U, wifi);
  assert(probe.active() && probe_port.last.method == Method::GetStatus);
  probe_port.ready = true;
  probe.tick(102U, wifi);
  assert(!probe.active() && probe_port.writes == 0U);
  assert(probe.read(config.endpoints[0], 102U, wifi, observed) && observed.available);
  assert(!probe.read(config.endpoints[1], 102U, wifi, observed));
  assert(!probe.read(config.endpoints[0], 102U, {true, 2U}, observed));
  assert(!probe.read(config.endpoints[0], 30100U, wifi, observed));
  // An idle disconnect or clock regression must erase earlier evidence,
  // even when a caller later supplies the same station generation/time.
  probe.tick(103U, {false, 1U});
  probe.tick(104U, wifi);
  assert(!probe.read(config.endpoints[0], 104U, wifi, observed));
  probe_port.expected_deadline = 10200U;
  assert(probe.start(config.endpoints[0], 200U, wifi));
  probe_port.ready = true;
  probe.tick(201U, wifi);
  probe_port.ready = true;
  probe.tick(202U, wifi);
  assert(probe.read(config.endpoints[0], 202U, wifi, observed));
  probe.tick(201U, wifi);
  probe.tick(203U, wifi);
  assert(!probe.read(config.endpoints[0], 203U, wifi, observed));
  probe_port.expected_deadline = 10300U;
  assert(probe.start(config.endpoints[0], 300U, wifi));
  probe.tick(301U, {false, 1U});
  assert(!probe.active() && probe_port.writes == 0U);
  assert(!probe.read(config.endpoints[0], 302U, wifi, observed));

  // Exercise the same evidence-gated transport used by the native owner.
  FakePort qualified_port;
  qualified_port.expected_deadline = 11000U;
  r::ShellyCommissioningProbe qualified_probe(config, qualified_port);
  o::ShellyMaintenanceAdapter qualified_adapter(mapped, mapped.size(), qualified_port);
  r::ShellyCommissioningTransport qualified(qualified_adapter, qualified_probe);
  auto command = req;
  command.command.endpoint = config.endpoints[0];
  command.command.due_ms = 1000U;
  command.deadline_ms = 13000U;
  assert(!qualified.start(command));
  assert(qualified_probe.start(config.endpoints[0], 1000U, wifi));
  qualified_port.ready = true;
  qualified.observe(1001U, wifi);
  qualified_port.ready = true;
  qualified.observe(1002U, wifi);
  command.command.due_ms = 1002U;
  command.deadline_ms = 13002U;
  qualified_port.expected_deadline = command.deadline_ms;
  assert(qualified.start(command));
  for (std::uint64_t step = 1U; step <= 8U; ++step) {
    qualified_port.ready = true;
    qualified_port.reported_on = true;
    const auto now = 1002U + step * 1000U;
    qualified.observe(now, wifi);
    assert(qualified.poll(command, now, result) == (step == 8U));
  }
  assert(result.reported_relay == o::PhysicalOutputState::On);
  assert(qualified_probe.read(command.command.endpoint, 9002U, wifi, observed));
  assert(observed.output && !observed.has_power);
  assert(!qualified_probe.read(command.command.endpoint, 31000U, wifi, observed));
  command.command.due_ms = 9003U;
  command.deadline_ms = 21003U;
  qualified_port.expected_deadline = command.deadline_ms;
  assert(qualified.start(command));
  qualified.observe(9004U, {false, 1U});
  assert(qualified.poll(command, 9004U, result));
  assert(result.result.status == o::TransportStatus::Failed);
  assert(qualified_port.writes == 1U);

  FakePort sweep_port;
  r::ShellyCommissioningProbe sweep(config, sweep_port);
  sweep_port.expected_deadline = 11000U;
  assert(sweep.startPass(1000U, wifi));
  for (std::size_t i = 0U; i < config.targets.count; ++i) {
    const auto now = 1000U + i * 2U;
    assert(sweep.active() && !sweep.startPass(now, wifi));
    assert(sweep_port.last.method == Method::GetDeviceInfo);
    sweep_port.ready = true;
    sweep.tick(now + 1U, wifi);
    sweep_port.expected_deadline = now + 2U + 10000U;
    sweep_port.ready = true;
    sweep.tick(now + 2U, wifi);
  }
  assert(!sweep.active() && sweep_port.writes == 0U && sweep_port.dispatches == 12U);
  for (auto endpoint : config.endpoints)
    assert(sweep.read(endpoint, 1012U, wifi, observed));
  assert(!sweep.startPass(1012U, wifi));
  sweep_port.expected_deadline = 11013U;
  assert(sweep.startPass(1013U, wifi, true));
  std::uint64_t observed_ms{};
  assert(!sweep.read(config.endpoints[1], 1013U, wifi, observed));
  assert(sweep.readObservation(config.endpoints[1], 1013U, wifi, observed, observed_ms));
  assert(observed_ms == 1002U && sweep_port.writes == 0U);
  assert(!sweep.readObservation(config.endpoints[0], 1013U, wifi, observed, observed_ms));
  sweep.revoke();
  assert(!sweep.readObservation(config.endpoints[1], 1013U, wifi, observed, observed_ms));

  FakePort shared;
  o::ShellyMaintenanceAdapter multi(bindings, bindings.size(), shared);
  assert(multi.valid() && !multi.handles(1U));
  std::uint64_t last_token = 0U;
  for (const auto& target : bindings) {
    req.command.endpoint = target.endpoint;
    ++req.command.sequence;
    assert(multi.handles(target.endpoint) && multi.start(req));
    for (auto method : {Method::GetDeviceInfo, Method::GetStatus, Method::Set, Method::GetStatus}) {
      assert(!multi.poll(req, 101U, result));
      assert(shared.last.method == method && shared.last.token > last_token);
      assert(o::sameShellyChannel(shared.last.target, target.channel));
      last_token = shared.last.token;
      shared.ready = true;
      shared.reported_on = true;
      const bool complete = multi.poll(req, 102U, result);
      if (complete)
        assert(result.result.status == o::TransportStatus::Completed);
    }
    assert(o::sameAsyncRequest(req, result.request));
  }
  assert(shared.writes == 6U && shared.dispatches == 24U);
  auto invalid = bindings;
  invalid[1].endpoint = invalid[0].endpoint;
  o::ShellyMaintenanceAdapter duplicate(invalid, invalid.size(), shared);
  assert(!duplicate.valid() && duplicate.handles(req.command.endpoint) && !duplicate.start(req));
  invalid = bindings;
  invalid[1].channel = invalid[0].channel;
  o::ShellyMaintenanceAdapter duplicateChannel(invalid, invalid.size(), shared);
  assert(!duplicateChannel.valid());

  // Runtime rebind is possible only when the old transport is drained.
  FakePort rebind_port;
  auto initial = bindings[0];
  o::ShellyMaintenanceAdapter rebindable(initial, rebind_port);
  auto rebound = o::ShellyMaintenanceAdapter::Bindings{bindings[4]};
  auto first = req;
  first.command.endpoint = initial.endpoint;
  assert(rebindable.start(first));
  assert(!rebindable.replaceBindings(rebound, 1U));
  rebindable.cancel(first);
  assert(rebindable.replaceBindings(rebound, 1U));
  assert(!rebindable.handles(initial.endpoint) && rebindable.handles(rebound[0].endpoint));
  assert(!rebindable.start(first));
  first.command.endpoint = rebound[0].endpoint;
  assert(rebindable.start(first));
  rebindable.cancel(first);
  assert(rebindable.replaceBindings({}, 0U) && !rebindable.valid());
  assert(!rebindable.handles(first.command.endpoint));
  FakePort fresh_port;
  fresh_port.expected_deadline = 10100U;
  r::ShellyCommissioningProbe fresh(config, fresh_port);
  assert(fresh.start(config.endpoints[0], 100U, wifi));
  auto new_config = config;
  new_config.targets.count = 1U;
  new_config.targets.locations[0] = config.targets.locations[4];
  new_config.endpoints[0] = config.endpoints[4];
  assert(new_config.valid());
  assert(!fresh.replaceConfig(new_config));
  fresh_port.ready = true;
  fresh.tick(101U, wifi);
  fresh_port.ready = true;
  fresh.tick(102U, wifi);
  assert(fresh.read(config.endpoints[0], 102U, wifi, observed));
  assert(fresh.replaceConfig(new_config));
  assert(!fresh.read(config.endpoints[0], 103U, wifi, observed));
  assert(!fresh.read(new_config.endpoints[0], 103U, wifi, observed));
  assert(fresh.replaceConfig({}));
}
