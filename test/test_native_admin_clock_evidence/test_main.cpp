#include "climate/runtime/admin/ClockEvidenceConsumer.h"
#include "climate/runtime/admin/NativeClockAdmission.h"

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
  CycleSnapshotMailbox mailbox(1U);
  CycleEvidence evidence{};
  evidence.rtc = {true, utc};
  ClockEvidenceConsumer consumer({2000U, 10000U, 2U});
  check(mailbox.publish(100U, evidence));
  check(!consumer.observe(mailbox, 100U));
  CycleSnapshot sample{};
  check(mailbox.read(100U, 0U, sample) == SnapshotReadStatus::Fresh);
  check(consumer.confirm(sample, 100U, utc));
  check(consumer.observe(mailbox, 500U));
  evidence.rtc.unix_time_s = utc + 1U;
  check(mailbox.publish(1100U, evidence));
  check(consumer.observe(mailbox, 1200U));
  check(consumer.trusted(1200U));
  // An invalid intermediate generation cannot be hidden by recovery.
  evidence.rtc = {};
  check(mailbox.publish(2100U, evidence));
  evidence.rtc = {true, utc + 3U};
  check(mailbox.publish(3100U, evidence));
  check(!consumer.observe(mailbox, 3100U));
  check(!consumer.trusted(3100U));
  check(!consumer.observe(mailbox, 3100U));
  check(mailbox.read(3100U, 0U, sample) == SnapshotReadStatus::Fresh);
  check(consumer.confirm(sample, 3100U, utc + 3U));
  check(!consumer.observe(mailbox, 5101U));
  check(!consumer.trusted(5101U));
  check(!consumer.confirm(sample, 5101U, utc + 3U));
  check(consumer.confirm(sample, 3100U, utc + 3U));
  CycleSnapshotMailbox reboot(2U);
  check(reboot.publish(3100U, evidence));
  check(!consumer.observe(reboot, 3100U));
  check(!consumer.trusted(3100U));
  check(consumer.confirm(sample, 3100U, utc + 3U));
  sample.evidence.rtc.unix_time_s += 1U;
  check(!consumer.observe(sample, 3101U));

  NativeClockAdmission admission({2000U, 10000U, 2U});
  CycleSnapshotMailbox native(3U);
  check(native.publish(100U, {}));
  check(native.read(100U, 0U, sample) == SnapshotReadStatus::Fresh);
  check(!admission.confirm(sample, 100U, utc));
  evidence.rtc = {true, utc + 1U};
  check(native.publish(1100U, evidence));
  check(native.read(1100U, 0U, sample) == SnapshotReadStatus::Fresh);
  check(admission.confirm(sample, 1100U, utc + 1U));
  check(admission.trusted(1100U));
  admission.observe(native, 1200U);
  check(admission.trustedNow([] { return 1200U; }));
  check(!admission.trusted(3101U));
  check(!admission.trusted(1200U));
  check(!admission.confirm(sample, 1100U, utc + 1U));
  NativeClockAdmission gap({2000U, 10000U, 2U});
  check(gap.confirm(sample, 1100U, utc + 1U));
  evidence.rtc = {};
  check(native.publish(2100U, evidence));
  evidence.rtc = {true, utc + 3U};
  check(native.publish(3100U, evidence));
  gap.observe(native, 3100U);
  check(!gap.trusted(3100U));
  check(native.read(3100U, 0U, sample) == SnapshotReadStatus::Fresh);
  check(!gap.confirm(sample, 3100U, utc + 3U));
  NativeClockAdmission invalid({2000U, 10000U, 2U});
  invalid.revoke(); // Pre-enrollment absence must not prevent initial confirmation.
  check(invalid.confirm(sample, 3100U, utc + 3U));
  invalid.revoke();
  check(!invalid.trusted(3100U));
  check(!invalid.confirm(sample, 3100U, utc + 3U));
}
