#include "climate/runtime/network/ShellyReadOnlyMailbox.h"

#include <cassert>

namespace o = growbox::app::output;
namespace r = growbox::app::climate_io::runtime;

void testShellyReadOnlyMailbox() {
  r::ShellyReadOnlyLocation location{{192, 168, 10, 20}, {{2, 2, 3, 4, 5, 6}, 4, 3, false}};
  r::ShellyReadOnlyMailbox box(location);
  o::ShellyRpcRequest req{1, o::ShellyRpcMethod::GetStatus, location.channel, false};
  o::ShellyRpcResponse response{};
  std::uint64_t now = 100;
  unsigned exchanges = 0;
  auto clock = [&] { return now; };
  auto exchange = [&](const auto& request, auto& out) {
    ++exchanges;
    out = {request.token,
           request.method,
           true,
           request.target,
           {request.target, true, true, true, 2.0F}};
    return true;
  };
  assert(box.idle());
  assert(box.submit(req, now, 200));
  assert(!box.idle() && !box.submit(req, now, 200));
  assert(!box.poll(now, response) && exchanges == 0);
  assert(box.workOnce(clock, exchange) && exchanges == 1);
  assert(!box.workOnce(clock, exchange));
  assert(box.poll(now, response) && response.ok && response.status.output);
  assert(box.idle() && !box.submit(req, now, 200));
  ++req.token;
  assert(box.submit(req, now, 200));
  box.cancel();
  assert(!box.idle());
  assert(box.workOnce(clock, exchange));
  assert(box.poll(now, response) && !response.ok && response.token == req.token);
  ++req.token;
  assert(box.submit(req, now, 200));
  now = 200;
  assert(box.workOnce(clock, exchange) && exchanges == 1);
  assert(box.poll(now, response) && !response.ok);
  ++req.token;
  assert(box.submit(req, now, 300));
  assert(box.workOnce(clock, [&](const auto& request, auto& out) {
    const bool ok = exchange(request, out);
    now = 300;
    return ok;
  }));
  assert(box.poll(now, response) && !response.ok);
  ++req.token;
  req.method = o::ShellyRpcMethod::Set;
  req.target.actuator = true;
  assert(!box.submit(req, now, 400));
  req.method = o::ShellyRpcMethod::GetStatus;
  req.target.component = 2;
  assert(!box.submit(req, now, 400));
  req.target.component = 3;
  assert(box.submit(req, now, 400));
  assert(box.workOnce(clock, [&](const auto& request, auto& out) {
    exchange(request, out);
    ++out.token;
    return true;
  }));
  r::ShellyReadOnlyDiagnostic diagnostic{};
  using Completion = r::ShellyReadOnlyCompletion;
  using Http = r::ShellyReadOnlyHttpResult;
  assert(box.poll(now, response, &diagnostic) && !response.ok && box.idle());
  assert(diagnostic.completion == Completion::InvalidReply);
  ++req.token;
  assert(box.submit(req, now, 400));
  assert(box.workOnceDetailed(clock, [](const auto&, auto&) { return Http::HttpUnauthorized; }));
  assert(box.poll(now, response, &diagnostic) && !response.ok);
  assert(diagnostic.completion == Completion::HttpFailure &&
         diagnostic.http == Http::HttpUnauthorized);
  ++req.token;
  assert(box.submit(req, now, 400));
  assert(box.workOnceDetailed(clock, [&](const auto& request, auto& out) {
    exchange(request, out);
    return Http::Ok;
  }));
  box.cancel();
  assert(box.poll(now, response, &diagnostic) && !response.ok);
  assert(diagnostic.completion == Completion::Cancelled);
  ++req.token;
  assert(box.submit(req, now, 400));
  assert(box.workOnceDetailed(clock, [&](const auto& request, auto& out) {
    exchange(request, out);
    return Http::Ok;
  }));
  assert(box.poll(400, response, &diagnostic) && !response.ok);
  assert(diagnostic.completion == Completion::Deadline);
  assert(!box.poll(now, response, &diagnostic));
  assert(diagnostic.completion == Completion::Unavailable);

  r::ShellyReadOnlyTargets targets{};
  targets.count = 6U;
  for (std::size_t i = 0; i < 4U; ++i) {
    targets.locations[i] = location;
    targets.locations[i].channel.component = static_cast<std::uint8_t>(i);
  }
  for (std::size_t i = 4U; i < 6U; ++i) {
    targets.locations[i] = location;
    targets.locations[i].ipv4[3] = static_cast<std::uint8_t>(i + 30U);
    targets.locations[i].channel.mac[5] = static_cast<std::uint8_t>(i + 10U);
    targets.locations[i].channel.generation = 3U;
    targets.locations[i].channel.component = 0U;
  }
  assert(targets.valid());
  auto invalid = targets;
  invalid.locations[1] = invalid.locations[0];
  assert(!invalid.valid());
  invalid = targets;
  invalid.locations[4].ipv4 = invalid.locations[0].ipv4;
  assert(!invalid.valid());
  invalid = targets;
  invalid.locations[1].ipv4[3]++;
  assert(!invalid.valid());
  invalid = targets;
  invalid.locations[4].channel.component = 1U;
  assert(!invalid.valid());
  invalid = targets;
  invalid.count = 7U;
  assert(!invalid.valid());

  r::ShellyReadOnlyMailbox shared(targets);
  for (std::size_t i = 0; i < targets.count; ++i) {
    o::ShellyRpcRequest read{i + 1U, o::ShellyRpcMethod::GetStatus, targets.locations[i].channel,
                             false};
    assert(shared.submit(read, now, 400));
    assert(!shared.submit(read, now, 400));
    assert(shared.workOnce(clock, exchange));
    assert(shared.poll(now, response, &diagnostic) && response.ok);
    assert(o::sameShellyChannel(response.observed, read.target));
  }
  o::ShellyRpcRequest unknown{7U, o::ShellyRpcMethod::GetStatus, location.channel, false};
  unknown.target.mac[5] = 99U;
  assert(!shared.submit(unknown, now, 400));
  r::ShellyReadOnlyMailbox rejected(invalid);
  unknown.target = targets.locations[0].channel;
  assert(!rejected.submit(unknown, now, 400));

  auto replacement = r::ShellyReadOnlyTargets::single(targets.locations[5]);
  o::ShellyRpcRequest old{7U, o::ShellyRpcMethod::GetStatus, targets.locations[0].channel, false};
  assert(shared.submit(old, now, 400));
  assert(!shared.replaceTargets(replacement));
  assert(shared.workOnce(clock, [&](const auto& request, auto& out) {
    assert(!shared.replaceTargets(replacement));
    return exchange(request, out);
  }));
  assert(!shared.replaceTargets(replacement));
  assert(shared.poll(now, response) && response.ok);
  assert(shared.replaceTargets(replacement));
  ++old.token;
  assert(!shared.submit(old, now, 400));
  auto next = old;
  next.target = replacement.locations[0].channel;
  next.token = 7U;
  assert(!shared.submit(next, now, 400)); // old wire token is never reused
  ++next.token;
  assert(shared.submit(next, now, 400));
  assert(shared.workOnce(clock, exchange) && shared.poll(now, response) && response.ok);
  assert(shared.replaceTargets({}));
  ++next.token;
  assert(!shared.submit(next, now, 400));

  // Switching mode is explicit; a meter cannot be promoted by a request.
  location.channel.actuator = true;
  auto writable = r::ShellyReadOnlyTargets::single(location);
  r::ShellyReadOnlyMailbox maintenance(writable, r::ShellyRpcAccess::Maintenance);
  o::ShellyRpcRequest set{1U, o::ShellyRpcMethod::Set, location.channel, true};
  const auto before_cancel = exchanges;
  assert(maintenance.submit(set, now, 400));
  maintenance.cancel(true);
  assert(maintenance.idle() && !maintenance.workOnce(clock, exchange));
  assert(exchanges == before_cancel);
  ++set.token;
  assert(maintenance.submit(set, now, 400));
  assert(maintenance.workOnce(clock, exchange));
  assert(maintenance.poll(now, response) && response.ok);
  ++set.token;
  assert(maintenance.submit(set, now, 400));
  assert(maintenance.workOnce(clock, [&](const auto& request, auto& out) {
    maintenance.cancel(true);
    return exchange(request, out);
  }));
  assert(maintenance.idle() && !maintenance.poll(now, response));
  // Queue authorization expires independently of the overall reply budget.
  now = 1000U;
  ++set.token;
  const auto before_expiry = exchanges;
  assert(maintenance.submit(set, now, 13000U));
  now += r::ShellyReadOnlyMailbox::kWriteDispatchLeaseMs;
  assert(maintenance.workOnce(clock, exchange));
  assert(exchanges == before_expiry);
  assert(maintenance.poll(now, response, &diagnostic) && !response.ok);
  assert(diagnostic.completion == Completion::Deadline);
  assert(maintenance.idle() && !maintenance.submit(set, now, 13000U));

  // A shorter overall deadline wins; a timely dispatch may receive its
  // response after the dispatch lease, provided the overall deadline holds.
  ++set.token;
  assert(maintenance.submit(set, now, now + 10U));
  now += 10U;
  assert(maintenance.workOnce(clock, exchange) && exchanges == before_expiry);
  assert(maintenance.poll(now, response, &diagnostic) && !response.ok);
  ++set.token;
  assert(maintenance.submit(set, now, 13000U));
  now += r::ShellyReadOnlyMailbox::kWriteDispatchLeaseMs - 1U;
  assert(maintenance.workOnce(clock, [&](const auto& request, auto& out) {
    const bool ok = exchange(request, out);
    now += 500U;
    return ok;
  }));
  assert(maintenance.poll(now, response, &diagnostic) && response.ok);
  assert(exchanges == before_expiry + 1U);
  writable.locations[0].channel.actuator = false;
  r::ShellyReadOnlyMailbox meter(writable, r::ShellyRpcAccess::Maintenance);
  assert(!meter.submit(set, now, 400));
}
