#include "climate/storage/CompleteLogTail.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
using namespace growbox::app::climate_io::storage;

static void check(const char* data, std::size_t capacity, const char* expected) {
  auto* file = std::tmpfile();
  assert(file);
  const auto length = std::strlen(data);
  assert(std::fwrite(data, 1, length, file) == length);
  assert(std::fflush(file) == 0);
  char buffer[128]{};
  const auto result = readCompleteLogTail(file, buffer, capacity);
  assert(result.ok && result.size == std::strlen(expected));
  assert(std::memcmp(buffer, expected, result.size) == 0);
  assert(std::fclose(file) == 0);
}
int main() {
  check("", 12, "");
  check("a\nbb\nccc\n", 12, "a\nbb\nccc\n");
  check("a\nbb\nccc\n", 7, "bb\nccc\n");
  check("a\nbb\nccc\n", 6, "ccc\n");
  check("a\nbb\nccc", 7, "bb\n");
  check("a\nbb\ncccccccccc", 5, "");
  check("partial", 7, "");
  check("a\n", 1, "");
  check("a\n", 2, "a\n");
  assert(!readCompleteLogTail(nullptr, nullptr, 0).ok);
  auto* file = std::tmpfile();
  assert(file);
  char buffer[2]{};
  assert(!readCompleteLogTail(file, buffer, 0).ok);
  assert(!readCompleteLogTail(file, buffer, 16385).ok);
  std::fclose(file);
  std::puts("COMPLETE_LOG_TAIL_PASS");
}
