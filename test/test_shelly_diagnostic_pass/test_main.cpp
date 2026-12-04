#include "climate/runtime/network/ShellyDiagnosticPass.h"

#include <cassert>

namespace r = growbox::app::climate_io::runtime;
namespace o = growbox::app::output;

namespace {
struct FakeWorker {
  static inline unsigned starts = 0U;
  static inline unsigned submissions = 0U;
  static inline bool deny_first_identity = false;

  explicit FakeWorker(r::ShellyReadOnlyTargets) {}
  bool begin() {
    ++starts;
    return true;
  }
  bool submit(const o::ShellyRpcRequest& request, std::uint64_t) {
    assert(!pending && request.method != o::ShellyRpcMethod::Set);
    assert(request.token == ++submissions);
    last = request;
    pending = true;
    return true;
  }
  bool poll(o::ShellyRpcResponse& response, r::ShellyReadOnlyDiagnostic* diagnostic) {
    if (!pending)
      return false;
    pending = false;
    if (cancelled || (deny_first_identity && last.token == 1U)) {
      *diagnostic = {r::ShellyReadOnlyCompletion::HttpFailure,
                     r::ShellyReadOnlyHttpResult::HttpUnauthorized};
      response = {};
    } else {
      *diagnostic = {r::ShellyReadOnlyCompletion::Completed};
      response = {last.token, last.method, true, last.target,
                  {last.target, true, false, true, 0.0F}};
    }
    return true;
  }
  bool idle() const {
    return !pending;
  }
  void cancel() {
    cancelled = true;
  }
  bool pending = false;
  bool cancelled = false;
  o::ShellyRpcRequest last{};
};

r::ShellyReadOnlyTargets targets() {
  r::ShellyReadOnlyTargets result{};
  result.count = 6U;
  for (std::size_t i = 0; i < 4U; ++i)
    result.locations[i] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 4,
                                               static_cast<std::uint8_t>(i), false}};
  result.locations[4] = {{192, 168, 1, 21}, {{2, 1, 2, 3, 4, 6}, 3, 0, false}};
  result.locations[5] = {{192, 168, 1, 22}, {{2, 1, 2, 3, 4, 7}, 3, 0, false}};
  return result;
}
} // namespace

int main() {
  using State = r::ShellyProbeState;
  using Failure = r::ShellyProbeFailure;
  r::ShellyDiagnosticPass<FakeWorker> pass(targets());
  assert(!pass.start(100U, {false, 0U}));
  assert(pass.start(100U, {true, 1U}));
  for (unsigned i = 1U; i <= 12U; ++i)
    pass.tick(100U + i, {true, 1U});
  assert(!pass.active() && FakeWorker::starts == 1U && FakeWorker::submissions == 12U);
  for (std::size_t i = 0; i < 6U; ++i)
    assert(pass.result(i)->state == State::Completed && pass.result(i)->status.available);
  assert(!pass.start(200U, {true, 1U}));
  pass.tick(200U, {true, 3U});
  assert(pass.result(0)->state == State::Expired && !pass.result(0)->status.available);
  assert(pass.result(5)->diagnostic.failure == Failure::Disconnected);

  FakeWorker::submissions = 0U;
  FakeWorker::deny_first_identity = true;
  r::ShellyDiagnosticPass<FakeWorker> mixed(targets());
  assert(mixed.start(100U, {true, 1U}));
  for (unsigned i = 1U; i <= 11U; ++i)
    mixed.tick(100U + i, {true, 1U});
  assert(!mixed.active() && FakeWorker::submissions == 11U);
  assert(mixed.result(0)->state == State::Failed);
  assert(mixed.result(0)->diagnostic.worker.http == r::ShellyReadOnlyHttpResult::HttpUnauthorized);
  assert(mixed.result(5)->state == State::Completed);

  FakeWorker::submissions = 0U;
  r::ShellyDiagnosticPass<FakeWorker> timeout(targets());
  assert(timeout.start(100U, {true, 1U}));
  timeout.tick(10100U, {true, 1U});
  timeout.tick(10101U, {true, 1U});
  assert(!timeout.active() && FakeWorker::submissions == 1U);
  assert(timeout.result(0)->diagnostic.failure == Failure::Deadline);
  assert(timeout.result(1)->state == State::Idle);
}
