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

  using C = NetworkClockCorrection;
  check(networkClockCorrection(utc, 1000U, true, false, 1U, 1000U, 0U, false, 0U) == C::Recover);
  check(networkClockCorrection(utc, 1000U, false, false, 1U, 1000U, 0U, false, 0U) == C::NotReady);
  check(networkClockCorrection(utc, 1000U, true, false, 0U, 1000U, 0U, false, 0U) == C::NotReady);
  check(networkClockCorrection(utc, 4001U, true, false, 1U, 1000U, 0U, false, 0U) == C::NotReady);
  check(networkClockCorrection(utc, 999U, true, true, 1U, 1000U, utc, false, 0U) == C::NotReady);
  check(networkClockCorrection(utc, 2000U, true, true, 1U, 1000U, utc - 1U, false, 0U) ==
        C::InSync);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, utc + 2U, false, 0U) ==
        C::InSync);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, utc + 3U, false, 0U) ==
        C::Correct);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, utc - 300U, false, 0U) ==
        C::Correct);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, utc + 301U, false, 0U) ==
        C::LargeSkew);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, 0U, false, 0U) == C::LargeSkew);
  check(networkClockCorrection(utc, 1000U, true, true, 1U, 1000U, utc + 3U, true, 999U) ==
        C::RateLimited);
  check(networkClockCorrection(utc, 86401000U, true, true, 1U, 86401000U, utc + 3U, true, 1000U) ==
        C::Correct);
  check(networkClockCorrection(utc, 1000U, true, false, 1U, 1000U, 0U, true, 999U) == C::Recover);
}
