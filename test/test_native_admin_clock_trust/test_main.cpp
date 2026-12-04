#include "climate/runtime/admin/ClockTrust.h"

#include <cstdlib>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  constexpr std::uint64_t utc = 1796000000U;
  ClockTrust trust({2000U, 5000U, 2U});
  check(!trust.observe({true, utc}, 100U));
  check(!trust.confirm({false, utc}, 100U, utc));
  check(!trust.confirm({true, utc + 3U}, 100U, utc));
  check(trust.confirm({true, utc}, 100U, utc));
  check(trust.observe({true, utc + 1U}, 1100U));
  check(trust.trusted(3100U));
  check(!trust.trusted(3101U));
  check(!trust.observe({true, utc + 3U}, 3101U));
  check(!trust.observe({true, utc + 4U}, 4100U));
  check(trust.confirm({true, utc}, 100U, utc));
  check(trust.observe({true, utc + 2U}, 2100U));
  check(!trust.observe({true, utc + 1U}, 2200U));
  check(trust.confirm({true, utc}, 100U, utc));
  check(!trust.observe({true, utc + 5U}, 1100U));
  check(trust.confirm({true, utc}, 100U, utc));
  check(!trust.observe({true, utc + 1U}, 100U));
  check(trust.confirm({true, utc}, 100U, utc));
  check(trust.observe({true, utc + 2U}, 2100U));
  check(trust.observe({true, utc + 4U}, 4100U));
  check(trust.trusted(5100U));
  check(!trust.observe({true, utc + 5U}, 5101U));
  check(trust.confirm({true, utc}, 100U, utc));
  check(!trust.observe({false, 0U}, 1100U));
  check(!trust.observe({true, utc + 2U}, 2100U));
  ClockTrust disabled({});
  check(!disabled.confirm({true, utc}, 100U, utc));
}
