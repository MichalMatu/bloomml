#include "climate/input/rtc/NetworkClockSample.h"

#include <cstdlib>
#include <limits>

using namespace growbox::app::climate_io::runtime;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  constexpr std::uint64_t utc = 1796000000U;
  NetworkClockSample sample{utc, 1000U, 7U};
  std::uint64_t result = 0U;
  check(networkClockAtCapture(sample, true, 7U, 1000U, result) && result == utc);
  check(networkClockAtCapture(sample, true, 7U, 2999U, result) && result == utc + 1U);
  check(networkClockAtCapture(sample, true, 7U, 11000U, result) && result == utc + 10U);

  const auto reject = [&](NetworkClockSample candidate, bool ready, std::uint32_t generation,
                          std::uint64_t now) {
    result = utc;
    check(!networkClockAtCapture(candidate, ready, generation, now, result) && result == 0U);
  };
  reject(sample, false, 7U, 1000U);
  reject(sample, true, 8U, 1000U);
  reject({utc, 1000U, 0U}, true, 0U, 1000U);
  reject(sample, true, 7U, 999U);
  reject(sample, true, 7U, 11001U);
  reject(sample, true, 7U, std::numeric_limits<std::uint64_t>::max());
  reject({}, true, 7U, 1000U);
  reject({kNetworkClockMinUtc - 1U, 1000U, 7U}, true, 7U, 1000U);
  reject({kNetworkClockMaxUtc + 1U, 1000U, 7U}, true, 7U, 1000U);
  reject({kNetworkClockMaxUtc, 1000U, 7U}, true, 7U, 2000U);
  check(networkClockAtCapture({kNetworkClockMinUtc, 1000U, 7U}, true, 7U, 1000U, result) &&
        result == kNetworkClockMinUtc);
  check(networkClockAtCapture({kNetworkClockMaxUtc, 1000U, 7U}, true, 7U, 1000U, result) &&
        result == kNetworkClockMaxUtc);
}
