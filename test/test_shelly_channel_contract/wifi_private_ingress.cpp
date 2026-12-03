#include "climate/runtime/network/RuntimeWifiPrivateIngress.h"

#include <cassert>
#include <string>

namespace r = growbox::app::climate_io::runtime;

void testRuntimeWifiPrivateIngress() {
  using Result = r::PrivateIngressResult;
  const std::string synthetic = "4142 3132333435363738";
  r::RuntimeWifiConfig config{};
  r::RuntimeWifiPrivateIngress ingress;
  assert(ingress.consume('x', 0U, config) == Result::NotArmed);
  assert(ingress.arm(100U) && ingress.ownsInput());
  assert(!ingress.arm(101U));
  for (char byte : synthetic)
    assert(ingress.consume(byte, 102U, config) == Result::Consumed);
  assert(ingress.consume('\r', 103U, config) == Result::Consumed);
  assert(ingress.consume('\n', 104U, config) == Result::Ready);
  assert(!ingress.ownsInput() && !ingress.arm(105U));
  assert(config.ssid_length == 2U && config.password_length == 8U);
  r::clearRuntimeWifiConfig(config);
  r::RuntimeWifiPrivateIngress timeout;
  assert(timeout.arm(0U));
  assert(timeout.consume('4', 100U, config) == Result::Consumed);
  timeout.tick(30000U);
  assert(timeout.ownsInput());
  for (char byte : synthetic)
    assert(timeout.consume(byte, 30001U, config) == Result::Consumed);
  assert(timeout.consume('\n', 30002U, config) == Result::Rejected);
  assert(!timeout.ownsInput() && config.password_length == 0U);
  r::RuntimeWifiPrivateIngress malformed;
  assert(malformed.arm(0U));
  for (char byte : std::string("!socket set fan on"))
    assert(malformed.consume(byte, 100U, config) == Result::Consumed);
  assert(malformed.consume('\n', 101U, config) == Result::Rejected);
  r::RuntimeWifiPrivateIngress oversized;
  assert(oversized.arm(0U));
  for (unsigned i = 0; i < 192U; ++i)
    assert(oversized.consume('a', 100U, config) == Result::Consumed);
  assert(oversized.consume('\n', 101U, config) == Result::Rejected);
  assert(config.ssid_length == 0U && config.password_length == 0U);
}
