#pragma once

#include "climate/runtime/admin/NativeStatusJson.h"

namespace growbox::app::climate_io::runtime::admin {

enum class StatusReadResult : std::uint8_t { Ready, Unavailable, Stale, EncodingFailed };

struct StatusReadResponse {
  StatusReadResult result = StatusReadResult::Unavailable;
  std::size_t size = 0U;
};

// Offline read boundary, not a route or an authentication mechanism.
// The caller owns the buffer and supplies a monotonic clock and age policy.
// No serialization occurs while the mailbox lock is held.
template <typename Clock>
StatusReadResponse readNativeStatus(const CycleSnapshotMailbox& mailbox, const Clock& now,
                                    std::uint64_t max_age_ms, char* buffer,
                                    std::size_t capacity) noexcept {
  if (buffer == nullptr || capacity == 0U)
    return {StatusReadResult::EncodingFailed, 0U};
  buffer[0] = '\0';
  const auto before = now();
  CycleSnapshot snapshot{};
  const auto status = mailbox.read(before, max_age_ms, snapshot);
  if (status != SnapshotReadStatus::Fresh)
    return {status == SnapshotReadStatus::Stale ? StatusReadResult::Stale
                                                : StatusReadResult::Unavailable,
            0U};

  const auto size = encodeNativeStatus(snapshot, buffer, capacity);
  if (size == 0U)
    return {StatusReadResult::EncodingFailed, 0U};

  const auto after = now();
  if (after > kMaxWireInteger || after < before) {
    buffer[0] = '\0';
    return {StatusReadResult::Unavailable, 0U};
  }
  if (after - snapshot.captured_ms > max_age_ms) {
    buffer[0] = '\0';
    return {StatusReadResult::Stale, 0U};
  }
  return {StatusReadResult::Ready, size};
}

} // namespace growbox::app::climate_io::runtime::admin
