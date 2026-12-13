#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace growbox::app::climate_io::storage {

struct LogTailResult {
  bool ok = false;
  std::size_t size = 0U;
};

// One bounded read of the end of an already-open binary stream. Never
// return a partial first or last NDJSON record. Caller owns file lifetime.
inline LogTailResult readCompleteLogTail(std::FILE* file, char* buffer,
                                         std::size_t capacity) noexcept {
  if (!file || !buffer || capacity == 0U || capacity > 16384U || std::fseek(file, 0, SEEK_END) != 0)
    return {};
  const long end = std::ftell(file);
  if (end < 0)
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
  return {true, size};
}

} // namespace growbox::app::climate_io::storage
