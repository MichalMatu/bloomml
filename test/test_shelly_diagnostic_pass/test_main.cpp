#include "climate/runtime/admin/ShellyMeterSnapshot.h"
#include "climate/runtime/network/LocalShellyObservationRequest.h"
#include "climate/runtime/network/ShellyDiagnosticPass.h"
#include <cstring>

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
      response = {
          last.token, last.method, true, last.target, {last.target, true, false, true, 0.0F}};
    }
    return true;
  }
  bool idle() const {
    return !pending;
  }
  bool replaceTargets(const r::ShellyReadOnlyTargets&) {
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
    result.locations[i] = {{192, 168, 1, 20},
                           {{2, 1, 2, 3, 4, 5}, 4, static_cast<std::uint8_t>(i), false}};
  result.locations[4] = {{192, 168, 1, 21}, {{2, 1, 2, 3, 4, 6}, 3, 0, false}};
  result.locations[5] = {{192, 168, 1, 22}, {{2, 1, 2, 3, 4, 7}, 3, 0, false}};
  return result;
}
} // namespace

int main() {
  r::admin::ShellyMeterSnapshot meters(2U);
  o::ShellySwitchReadback measurement{};
  measurement.available = true;
  measurement.output = true;
  measurement.has_power = true;
  measurement.power_w = 0.0F;
  measurement.voltage_v = {true, 245.5F};
  measurement.current_a = {true, 0.0F};
  measurement.energy_wh = {true, 151.0F};
  measurement.temperature_c = {true, 41.5F};
  meters.publish(0U, 102U, {true, 1U}, 100U, measurement);
  auto frame = meters.read(103U, {true, 1U});
  assert(frame.count == 2U && frame.channels[0].status.available &&
         !frame.channels[1].status.available);
  char json[2048]{};
  assert(r::admin::encodeShellyMeters(frame, 103U, json, sizeof(json)));
  assert(std::strstr(json, "\"age_ms\":3") && std::strstr(json, "\"power_w\":0") &&
         std::strstr(json, "\"voltage_v\":245.5") && std::strstr(json, "\"output\":null"));
  assert(!std::strstr(json, "mac") && !std::strstr(json, "ipv4"));
  assert(!r::admin::encodeShellyMeters(frame, 103U, json, 8U));
  assert(meters.read(10099U, {true, 1U}).channels[0].status.available);
  assert(!meters.read(10100U, {true, 1U}).channels[0].status.available);
  assert(!meters.read(103U, {false, 1U}).channels[0].status.available);
  assert(!meters.read(103U, {true, 2U}).channels[0].status.available);
  assert(!meters.read(99U, {true, 1U}).channels[0].status.available);
  assert(r::admin::encodeShellyMeters(frame, 10100U, json, sizeof(json)));
  assert(!std::strstr(json, "245.5") && std::strstr(json, "\"power_w\":null"));
  meters.publish(0U, 104U, {true, 1U}, 0U, {});
  assert(!meters.read(104U, {true, 1U}).channels[0].status.available);
  assert(r::admin::encodeShellyMeters({}, 104U, json, sizeof(json)));
  assert(std::strstr(json, "\"channels\":[]"));
  // Bound snapshot refuses cross-channel evidence and only reveals the exact
  // requested fresh locator, not a list of operator-local addresses.
  const auto configured = targets();
  r::admin::ShellyMeterSnapshot bound(configured);
  measurement.channel = configured.locations[0].channel;
  bound.publish(0U, 102U, {true, 1U}, 100U, measurement);
  const auto bound_frame = bound.read(103U, {true, 1U});
  assert(bound_frame.channels[0].status.available);
  char locator[32]{};
  const auto& location = configured.locations[0];
  std::snprintf(locator, sizeof(locator), "shelly:%u.%u.%u.%u:%u",
                static_cast<unsigned>(location.ipv4[0]), static_cast<unsigned>(location.ipv4[1]),
                static_cast<unsigned>(location.ipv4[2]), static_cast<unsigned>(location.ipv4[3]),
                static_cast<unsigned>(location.channel.component));
  char request[96]{};
  std::snprintf(request, sizeof(request), "shelly:10.1.1.1:0,%s", locator);
  assert(r::admin::encodeShellyMeters(bound_frame, 103U, json, sizeof(json)));
  assert(!std::strstr(json, locator));
  assert(r::admin::encodeShellyMeters(bound_frame, 103U, json, sizeof(json), request));
  assert(std::strstr(json, locator) && std::strstr(json, "\"locator\":"));
  assert(r::admin::encodeShellyMeters(bound_frame, 10100U, json, sizeof(json), request));
  assert(!std::strstr(json, locator));
  assert(r::admin::encodeShellyMeters(bound_frame, 103U, json, sizeof(json), "shelly:10.1.1.1:0"));
  assert(!std::strstr(json, locator));
  measurement.channel = configured.locations[1].channel;
  bound.publish(0U, 105U, {true, 1U}, 104U, measurement);
  assert(!bound.read(106U, {true, 1U}).channels[0].status.available);
  // Resource capacity is a ceiling, not the physical inventory size.
  auto single = r::ShellyReadOnlyTargets::single(configured.locations[4]);
  assert(single.valid());
  auto subset = configured;
  subset.count = 2U;
  assert(subset.valid());
  auto mixed_subset = subset;
  mixed_subset.locations[1] = configured.locations[4];
  assert(mixed_subset.valid());
  auto duplicate = mixed_subset;
  duplicate.locations[1] = duplicate.locations[0];
  assert(!duplicate.valid());
  auto invalid_gen3 = single;
  invalid_gen3.locations[0].channel.component = 1U;
  assert(!invalid_gen3.valid());
  auto too_many = configured;
  too_many.count = configured.locations.size() + 1U;
  assert(!too_many.valid());
  r::ShellyReadOnlyTargets decoded{};
  assert(
      r::decodeLocalShellyObservationRequest("shelly observe C0A801140201020304050402", decoded));
  assert(decoded.count == 1U && decoded.locations[0].channel.component == 2U &&
         !decoded.locations[0].channel.actuator);
  assert(
      !r::decodeLocalShellyObservationRequest("shelly observe C0A801140201020304050302", decoded));
  assert(
      !r::decodeLocalShellyObservationRequest("shelly observe 080808080201020304050402", decoded));
  assert(!r::decodeLocalShellyObservationRequest(
      "shelly observe C0A801140201020304050402C0A801140201020304050402", decoded));
  assert(r::decodeLocalShellyObservationRequest("shelly observe clear", decoded) && !decoded.count);
  assert(bound.replaceBindings(single));
  assert(bound.read(106U, {true, 1U}).count == 1U);
  assert(!bound.read(106U, {true, 1U}).channels[0].status.available);
  assert(bound.replaceBindings({}) && bound.read(106U, {true, 1U}).count == 0U);
  using State = r::ShellyProbeState;
  using Failure = r::ShellyProbeFailure;
  using Pass = r::ShellyDiagnosticPass<FakeWorker>;
  auto read = [](const Pass& pass, std::size_t index, std::uint64_t now, r::WifiReadiness wifi) {
    Pass::ChannelResult result{};
    assert(pass.readResult(index, now, wifi, result));
    return result;
  };
  Pass pass(targets());
  assert(!pass.start(100U, {false, 0U}));
  assert(pass.start(100U, {true, 1U}));
  for (unsigned i = 1U; i <= 12U; ++i)
    pass.tick(100U + i, {true, 1U});
  assert(!pass.active() && FakeWorker::starts == 1U && FakeWorker::submissions == 12U);
  for (std::size_t i = 0; i < 6U; ++i) {
    const auto result = read(pass, i, 112U, {true, 1U});
    assert(result.state == State::Completed && result.status.available);
  }
  assert(read(pass, 0U, 113U, {true, 3U}).diagnostic.failure == Failure::Disconnected);
  assert(!read(pass, 0U, 113U, {false, 2U}).status.available);
  assert(read(pass, 0U, 111U, {true, 1U}).diagnostic.failure == Failure::ClockRegression);
  assert(read(pass, 0U, 10099U, {true, 1U}).status.available);
  assert(read(pass, 0U, 10100U, {true, 1U}).diagnostic.failure == Failure::Stale);
  Pass::ChannelResult invalid{};
  invalid.status.available = true;
  assert(!pass.readResult(6U, 112U, {true, 1U}, invalid) && !invalid.status.available);
  assert(!pass.start(200U, {true, 1U}));
  pass.tick(200U, {true, 3U});
  assert(read(pass, 0U, 200U, {true, 3U}).state == State::Expired);
  assert(!read(pass, 0U, 200U, {true, 3U}).status.available);
  assert(read(pass, 5U, 200U, {true, 3U}).diagnostic.failure == Failure::Disconnected);

  assert(!pass.restart(201U, {false, 0U}));
  assert(pass.restart(201U, {true, 3U}));
  assert(!pass.restart(202U, {true, 3U}));
  assert(!read(pass, 0U, 201U, {true, 3U}).status.available);
  for (unsigned i = 1U; i <= 12U; ++i)
    pass.tick(201U + i, {true, 3U});
  assert(!pass.active() && FakeWorker::starts == 1U && FakeWorker::submissions == 24U);
  assert(read(pass, 5U, 213U, {true, 3U}).state == State::Completed);
  assert(!pass.restart(212U, {true, 3U}));
  assert(pass.replaceTargets(single));
  assert(!read(pass, 0U, 214U, {true, 3U}).status.available);
  assert(pass.restart(214U, {true, 3U}));
  assert(!pass.replaceTargets(subset));
  pass.tick(215U, {true, 3U});
  pass.tick(216U, {true, 3U});
  assert(FakeWorker::starts == 1U && FakeWorker::submissions == 26U);
  assert(pass.replaceTargets({}) && !pass.restart(217U, {true, 3U}));
  FakeWorker::submissions = 0U;
  FakeWorker::deny_first_identity = true;
  r::ShellyDiagnosticPass<FakeWorker> mixed(targets());
  assert(mixed.start(100U, {true, 1U}));
  for (unsigned i = 1U; i <= 11U; ++i)
    mixed.tick(100U + i, {true, 1U});
  assert(!mixed.active() && FakeWorker::submissions == 11U);
  const auto failed = read(mixed, 0U, 111U, {true, 1U});
  assert(failed.state == State::Failed);
  assert(failed.diagnostic.worker.http == r::ShellyReadOnlyHttpResult::HttpUnauthorized);
  assert(read(mixed, 5U, 111U, {true, 1U}).state == State::Completed);

  FakeWorker::submissions = 0U;
  r::ShellyDiagnosticPass<FakeWorker> timeout(targets());
  assert(timeout.start(100U, {true, 1U}));
  timeout.tick(10100U, {true, 1U});
  timeout.tick(10101U, {true, 1U});
  assert(!timeout.active() && FakeWorker::submissions == 1U);
  assert(read(timeout, 0U, 10101U, {true, 1U}).diagnostic.failure == Failure::Deadline);
  assert(read(timeout, 1U, 10101U, {true, 1U}).state == State::Idle);
}
