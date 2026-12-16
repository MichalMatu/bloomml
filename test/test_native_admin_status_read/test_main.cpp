#include "climate/runtime/admin/NativeStatusRead.h"

#include <cstdio>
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
  CycleSnapshot scratch{};
  char buffer[16384] = "old";
  std::uint64_t time = 100U;
  const auto clock = [&] { return time; };
  const auto read = [&] {
    return readNativeStatus(mailbox, clock, 100U, buffer, sizeof(buffer), scratch);
  };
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
  check(readNativeStatus(mailbox, clock, 100U, buffer, 1U, scratch).result ==
        StatusReadResult::EncodingFailed);
  check(buffer[0] == '\0');
  unsigned calls = 0U;
  const auto expiring = [&] { return ++calls == 1U ? 200U : 201U; };
  check(readNativeStatus(mailbox, expiring, 100U, buffer, sizeof(buffer), scratch).result ==
        StatusReadResult::Stale);
  check(buffer[0] == '\0');
  calls = 0U;
  const auto regressing = [&] { return ++calls == 1U ? 200U : 199U; };
  check(readNativeStatus(mailbox, regressing, 100U, buffer, sizeof(buffer), scratch).result ==
        StatusReadResult::Unavailable);
  check(buffer[0] == '\0');
  evidence.outputs.available = true;
  evidence.outputs.captured_ms = 100U;
  evidence.outputs.count = evidence.outputs.entries.size();
  for (std::size_t i = 0; i < evidence.outputs.count; ++i)
    evidence.outputs.entries[i].endpoint =
        static_cast<decltype(evidence.outputs.entries[i].endpoint)>(i + 1U);
  check(mailbox.publish(100U, evidence));
  check(read().result == StatusReadResult::Ready);
  std::printf("snapshot bytes=%zu, max inventory JSON bytes=%zu\n", sizeof(CycleSnapshot),
              std::strlen(buffer));
}
