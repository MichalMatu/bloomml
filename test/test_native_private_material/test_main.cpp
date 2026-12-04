#include "climate/runtime/admin/NativePrivateMaterial.h"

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
  // Synthetic structural fixture; the two blobs are not TLS identities.
  std::string frame("BLM1");
  const auto append = [&](unsigned byte) { frame.push_back(static_cast<char>(byte)); };
  for (auto byte : {1U, 192U, 168U, 1U, 20U})
    append(byte);
  frame.append(16U, 's');
  frame.append(32U, 'd');
  for (auto byte : {0U, 100U, 192U, 168U, 1U, 10U, 2U, 2U, 3U, 4U, 5U, 6U, 4U, 0U, 1U,
                    0U, 2U, 0U, 2U})
    append(byte);
  frame.append("C1K1");
  NativePrivateMaterialView result{};
  check(decodeNativePrivateMaterial(frame, result));
  check(result.password.version == 1U && result.shelly.endpoints[0] == 100U);
  check(result.certificate == "C1" && result.private_key == "K1");
  check(result.certificate.data() == frame.data() + 76U);
  for (std::size_t size = 0U; size < frame.size(); ++size) {
    check(!decodeNativePrivateMaterial(std::string_view(frame).substr(0, size), result));
    check(result.password.version == 0U && result.certificate.empty() && result.private_key.empty());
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
}
