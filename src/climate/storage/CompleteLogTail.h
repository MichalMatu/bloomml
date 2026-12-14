#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace growbox::app::climate_io::storage {

struct LogTailResult {
  bool ok = false;
  std::size_t size = 0U;
};

struct LogPageResult {
  bool ok = false;
  std::size_t size = 0U;
  // Zero: oldest page reached. Negative: no complete record fits the window.
  // Positive: exclusive end offset for the next (older) page.
  long older_end = -1L;
};

// Bounded backward page over an already-open binary stream. -1 selects
// the current end; subsequent cursors must be complete-record boundaries.
// The caller owns file lifetime and session identity.
inline LogPageResult readCompleteLogPage(std::FILE* file, char* buffer,
                                         std::size_t capacity, long end_offset = -1L) noexcept {
  if (!file || !buffer || capacity == 0U || capacity > 16384U || std::fseek(file, 0, SEEK_END) != 0)
    return {};
  const long file_end = std::ftell(file);
  if (file_end < 0 || end_offset < -1L || end_offset > file_end)
    return {};
  const long end = end_offset == -1L ? file_end : end_offset;
  if (end_offset > 0L &&
      (std::fseek(file, end - 1L, SEEK_SET) != 0 || std::fgetc(file) != '\n'))
    return {};
  const long start = end > static_cast<long>(capacity) ? end - static_cast<long>(capacity) : 0L;
  bool starts_at_record = start == 0L;
  if (start > 0L) {
    if (std::fseek(file, start - 1L, SEEK_SET) != 0)
      return {};
    const int previous = std::fgetc(file);
    if (previous == EOF)
      return {};
    starts_at_record = previous == '\n';
  }
  if (std::fseek(file, start, SEEK_SET) != 0)
    return {};
  const auto wanted = static_cast<std::size_t>(end - start);
  const auto got = std::fread(buffer, 1U, wanted, file);
  if (got != wanted || std::ferror(file))
    return {};
  std::size_t first = 0U;
  if (!starts_at_record) {
    while (first < got && buffer[first] != '\n')
      ++first;
    if (first < got)
      ++first;
  }
  std::size_t last = got;
  while (last > first && buffer[last - 1U] != '\n')
    --last;
  const auto size = last - first;
  if (size && first)
    std::memmove(buffer, buffer + first, size);
  const long older_end = size ? start + static_cast<long>(first) : (start == 0L ? 0L : -1L);
  return {true, size, older_end};
}

// Existing recent-history contract remains unchanged.
inline LogTailResult readCompleteLogTail(std::FILE* file, char* buffer,
                                         std::size_t capacity) noexcept {
  const auto page = readCompleteLogPage(file, buffer, capacity);
  return {page.ok, page.size};
}

} // namespace growbox::app::climate_io::storage
