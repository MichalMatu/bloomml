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
  assert(box.workOnce(clock, exchange) && exchanges == 2);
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
}
