#include "climate/runtime/network/ShellyReadOnlyProbe.h"
#include <cassert>

namespace r = growbox::app::climate_io::runtime;
namespace o = growbox::app::output;
namespace {
struct FakeWorker {
  static inline bool fail_identity = false;
  explicit FakeWorker(r::ShellyReadOnlyLocation) {}
  bool begin() {
    return true;
  }
  bool submit(const o::ShellyRpcRequest& req, std::uint64_t) {
    assert(req.method != o::ShellyRpcMethod::Set && !pending);
    last = req;
    pending = true;
    return true;
  }
  bool poll(o::ShellyRpcResponse& reply, r::ShellyReadOnlyDiagnostic* diagnostic = nullptr) {
    if (!pending)
      return false;
    pending = false;
    if (fail_identity && last.method == o::ShellyRpcMethod::GetDeviceInfo) {
      reply = {};
      if (diagnostic)
        *diagnostic = {r::ShellyReadOnlyCompletion::HttpFailure,
                       r::ShellyReadOnlyHttpResult::HttpUnauthorized};
      return true;
    }
    if (diagnostic)
      *diagnostic = {r::ShellyReadOnlyCompletion::Completed};
    reply = {last.token, last.method, true, last.target, {last.target, true, true, true, 2.0F}};
    return true;
  }
  void cancel() {
    cancelled = true;
  }
  bool pending{}, cancelled{};
  o::ShellyRpcRequest last{};
};
} // namespace
void testShellyReadOnlyProbe() {
  r::ShellyReadOnlyLocation loc{};
  assert(r::parseShellyProbeLocation("C0A80A14 020203040506 4 3", loc));
  assert(!loc.channel.actuator && loc.channel.component == 3);
  assert(!r::parseShellyProbeLocation("08080808 020203040506 4 3", loc));
  assert(!r::parseShellyProbeLocation("C0A80A14 020203040506 3 3", loc));
  assert(!r::parseShellyProbeLocation("C0A80A14 020203040506 4 3 ", loc));
  assert(r::parseShellyProbeLocation("C0A80A14 020203040506 4 3", loc));
  using State = r::ShellyProbeState;
  r::ShellyReadOnlyProbe<FakeWorker> probe;
  assert(!probe.start(loc, 100, false));
  assert(probe.start(loc, 100, true));
  assert(probe.state() == State::Identity && !probe.status().available);
  probe.tick(101, true);
  assert(probe.state() == State::Channel && !probe.status().available);
  probe.tick(102, true);
  assert(probe.state() == State::Completed && probe.status().output);
  assert(!probe.start(loc, 103, true));
  probe.tick(104, false);
  assert(probe.state() == State::Expired && !probe.status().available);
  r::ShellyReadOnlyProbe<FakeWorker> expired;
  assert(expired.start(loc, 100, true));
  expired.tick(10100, true);
  assert(expired.state() == State::Failed && !expired.status().available);
  assert(expired.diagnostic().failure == r::ShellyProbeFailure::Deadline);
  expired.tick(10101, true);
  assert(expired.state() == State::Failed);
  assert(probe.diagnostic().failure == r::ShellyProbeFailure::Disconnected);
  FakeWorker::fail_identity = true;
  r::ShellyReadOnlyProbe<FakeWorker> denied;
  assert(denied.start(loc, 100, true));
  denied.tick(101, true);
  assert(denied.state() == State::Failed && !denied.status().available);
  assert(denied.diagnostic().phase == State::Identity);
  assert(denied.diagnostic().failure == r::ShellyProbeFailure::WorkerReply);
  assert(denied.diagnostic().worker.http == r::ShellyReadOnlyHttpResult::HttpUnauthorized);
  FakeWorker::fail_identity = false;
}
