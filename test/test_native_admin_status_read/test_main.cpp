#include "climate/runtime/admin/NativeStatusRead.h"

#include <cstdlib>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  CycleSnapshotMailbox mailbox(1U);
  char buffer[8192] = "old";
  std::uint64_t time = 100U;
  const auto clock = [&] { return time; };
  const auto read = [&] { return readNativeStatus(mailbox, clock, 100U, buffer, sizeof(buffer)); };
  check(read().result == StatusReadResult::Unavailable && buffer[0] == '\0');
  CycleEvidence evidence{};
  evidence.supervisor.available = true;
  check(mailbox.publish(100U, evidence));
  time = 200U;
  auto result = read();
  check(result.result == StatusReadResult::Ready && result.size == std::strlen(buffer));
  time = 201U;
  check(read().result == StatusReadResult::Stale && buffer[0] == '\0');
  time = 99U;
  check(read().result == StatusReadResult::Unavailable);
  time = 100U;
  check(readNativeStatus(mailbox, clock, 100U, buffer, 1U).result ==
        StatusReadResult::EncodingFailed);
  check(buffer[0] == '\0');
  unsigned calls = 0U;
  const auto expiring = [&] { return ++calls == 1U ? 200U : 201U; };
  check(readNativeStatus(mailbox, expiring, 100U, buffer, sizeof(buffer)).result ==
        StatusReadResult::Stale);
  check(buffer[0] == '\0');
  calls = 0U;
  const auto regressing = [&] { return ++calls == 1U ? 200U : 199U; };
  check(readNativeStatus(mailbox, regressing, 100U, buffer, sizeof(buffer)).result ==
        StatusReadResult::Unavailable);
  check(buffer[0] == '\0');
}
