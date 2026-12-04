#include "climate/runtime/admin/NativeAdminOrigin.h"
#include "climate/runtime/admin/NativeBootClockReference.h"
#include "climate/runtime/admin/NativePrivateIngress.h"

#include <cstdlib>
#include <string>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  const NativeBootClockReference reference{1796371200U, 1000U};
  std::uint64_t utc{};
  check(!reference.atCapture(999U, utc) && utc == 0U);
  check(reference.atCapture(1000U, utc) && utc == 1796371200U);
  check(reference.atCapture(3500U, utc) && utc == 1796371202U);
  check(reference.atCapture(121000U, utc) && utc == 1796371320U);
  check(!reference.atCapture(121001U, utc) && utc == 0U);
  check(!NativeBootClockReference{0U, 1U}.atCapture(1000U, utc));
  check(!NativeBootClockReference{4102444799U, 0U}.atCapture(1000U, utc));

  std::array<std::uint8_t, 4U> ip{};
  check(parseNativeAdminOrigin("https://192.168.1.20", ip));
  check(ip == std::array<std::uint8_t, 4U>{192U, 168U, 1U, 20U});
  check(parseNativeAdminOrigin("https://10.0.0.1", ip));
  check(parseNativeAdminOrigin("https://172.31.0.1", ip));
  for (auto invalid : {"http://192.168.1.20", "https://192.168.1.020", "https://192.168.1.20/",
                       "https://192.168.1.20:443", "https://192.168.1.20@192.168.1.21",
                       "https://192.168.1", "https://192.168.1.256", "https://192.168.1.0",
                       "https://192.168.1.255", "https://172.32.0.1", "https://8.8.8.8"}) {
    check(!parseNativeAdminOrigin(invalid, ip));
    check(ip == std::array<std::uint8_t, 4U>{});
  }
  // Synthetic structural fixture; the two blobs are not TLS identities.
  std::string frame("BLM1");
  const auto append = [&](unsigned byte) { frame.push_back(static_cast<char>(byte)); };
  for (auto byte : {1U, 192U, 168U, 1U, 20U})
    append(byte);
  frame.append(16U, 's');
  frame.append(32U, 'd');
  for (auto byte :
       {0U, 100U, 192U, 168U, 1U, 10U, 2U, 2U, 3U, 4U, 5U, 6U, 4U, 0U, 1U, 0U, 2U, 0U, 2U})
    append(byte);
  frame.append("C1K1");
  NativePrivateMaterialView result{};
  check(decodeNativePrivateMaterial(frame, result));
  check(result.password.version == 1U && result.shelly.endpoints[0] == 100U);
  check(result.certificate == "C1" && result.private_key == "K1");
  check(result.certificate.data() == frame.data() + 76U);
  for (std::size_t size = 0U; size < frame.size(); ++size) {
    check(!decodeNativePrivateMaterial(std::string_view(frame).substr(0, size), result));
    check(result.password.version == 0U && result.certificate.empty() &&
          result.private_key.empty());
  }
  for (const auto offset : {0U, 4U, 5U, 8U, 57U, 58U, 59U, 63U, 69U, 70U, 71U, 72U, 74U}) {
    auto invalid = frame;
    invalid[offset] = static_cast<char>(255U);
    // Endpoint 255 or 65380 is not inherently invalid in the wire contract.
    if (offset == 57U || offset == 58U)
      continue;
    check(!decodeNativePrivateMaterial(invalid, result));
  }
  auto invalid = frame;
  invalid.replace(9U, 16U, 16U, '\0');
  check(!decodeNativePrivateMaterial(invalid, result));
  invalid = frame;
  invalid.replace(25U, 32U, 32U, '\0');
  check(!decodeNativePrivateMaterial(invalid, result));
  invalid = frame;
  invalid[62U] = 20;
  check(!decodeNativePrivateMaterial(invalid, result));
  invalid = frame;
  invalid[71U] = 0;
  check(!decodeNativePrivateMaterial(invalid, result));
  check(!decodeNativePrivateMaterial(frame + "x", result));
  check(decodeNativePrivateMaterial(frame, result));
  clearNativePrivateMaterial(result);
  check(result.password.version == 0U && result.private_key.empty());

  std::string wire(2U, '\0');
  wire[0] = static_cast<char>(frame.size() / 256U);
  wire[1] = static_cast<char>(frame.size() % 256U);
  wire += frame;
  using State = NativePrivateState;
  NativePrivateIngress ingress;
  check(ingress.consume(wire, 100U) == State::Idle);
  check(ingress.arm(100U) && !ingress.arm(100U));
  for (std::size_t i = 0U; i < wire.size(); ++i) {
    const auto state = ingress.consume(std::string_view(wire).substr(i, 1U), 101U + i);
    check(state == (i + 1U == wire.size() ? State::Ready : State::Receiving));
  }
  check(ingress.material() && ingress.material()->certificate == "C1");
  check(ingress.material()->password.version == 1U);
  check(ingress.consume("discarded", 200U) == State::Ready);
  ingress.discard();
  check(!ingress.material() && !ingress.arm(201U));

  NativePrivateIngress excess;
  check(excess.arm(0U));
  check(excess.consume(wire + "x", 1U) == State::Rejected);
  check(!excess.material() && !excess.arm(2U));

  NativePrivateIngress expired;
  check(expired.arm(0U));
  check(expired.consume(std::string_view(wire).substr(0U, 10U), 1U) == State::Receiving);
  expired.tick(30000U);
  check(expired.consume(wire, 30001U) == State::Rejected && !expired.material());

  NativePrivateIngress regression;
  check(regression.arm(100U));
  check(regression.consume(wire, 99U) == State::Rejected);

  NativePrivateIngress oversized;
  check(oversized.arm(0U));
  check(oversized.consume(std::string(2U, static_cast<char>(255U)), 1U) == State::Rejected);

  NativePrivateIngress malformed;
  check(malformed.arm(0U));
  wire[2] = 'x';
  check(malformed.consume(wire, 1U) == State::Rejected && !malformed.material());
}
