#include "climate/runtime/admin/ServerOwner.h"
#include <cstdlib>

using namespace growbox::app::climate_io::runtime;
using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
struct Backend {
  ServerStartResult start() noexcept {
    return ServerStartResult::Started;
  }
  bool stop() noexcept {
    return true;
  }
};
} // namespace

int main() {
  WifiReadinessState wifi;
  ServerOwner owner;
  Backend backend;
  bool enabled = true;
  const auto read = [&] { return wifi.read(); };
  const auto service = [&] { owner.service([&] { return enabled; }, read, backend); };
  check(owner.admission(read) == 0U);
  wifi.observe(true);
  service();
  const auto first = owner.admission(read);
  check(first != 0U);
  wifi.observe(false);
  check(owner.admission(read) == 0U);
  wifi.observe(true);
  check(owner.admission(read) == 0U);
  service();
  service();
  const auto second = owner.admission(read);
  check(second > first);
  check(owner.admission([&] {
    enabled = false;
    service();
    enabled = true;
    service();
    return wifi.read();
  }) == 0U);
  check(owner.admission(read) > second);
  check(owner.admission([&] {
    enabled = false;
    service();
    return wifi.read();
  }) == 0U);
  check(owner.admission(read) == 0U);
  enabled = true;
  service();
  check(owner.admission(read) != 0U);
  // A fresh IP invalidates admission before the server owner's next poll.
  wifi.observe(true, {192U, 168U, 1U, 20U});
  check(owner.admission(read) == 0U);
  service();
  service();
  check(owner.admission(read) != 0U);
  wifi.observe(true, {192U, 168U, 1U, 21U});
  check(owner.admission(read) == 0U);
}
