#include "climate/storage/HistorySessionCatalog.h"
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
static void checkPages() {
  auto* file = std::tmpfile();
  assert(file);
  const char* data = "a\nbb\nccc\ndddd\npartial";
  assert(std::fwrite(data, 1, std::strlen(data), file) == std::strlen(data));
  assert(std::fflush(file) == 0);
  char buffer[128]{};
  const auto latest = readCompleteLogPage(file, buffer, 12);
  assert(latest.ok && std::string(buffer, latest.size) == "dddd\n");
  assert(latest.older_end == 9);
  // Appending new data cannot shift an already established older cursor.
  assert(std::fseek(file, 0, SEEK_END) == 0);
  assert(std::fputs("\nnew\n", file) >= 0);
  assert(std::fflush(file) == 0);
  const auto middle = readCompleteLogPage(file, buffer, 5, latest.older_end);
  assert(middle.ok && std::string(buffer, middle.size) == "ccc\n");
  assert(middle.older_end == 5);
  const auto first = readCompleteLogPage(file, buffer, 5, middle.older_end);
  assert(first.ok && std::string(buffer, first.size) == "a\nbb\n");
  assert(first.older_end == 0);
  const auto empty = readCompleteLogPage(file, buffer, 5, 0);
  assert(empty.ok && empty.size == 0 && empty.older_end == 0);
  assert(!readCompleteLogPage(file, buffer, 5, 3).ok);
  assert(!readCompleteLogPage(file, buffer, 5, 1000).ok);
  assert(!readCompleteLogPage(file, buffer, 5, -2).ok);
  // A record that cannot fit must not be reported as a complete archive.
  const auto too_small = readCompleteLogPage(file, buffer, 2, 9);
  assert(too_small.ok && too_small.size == 0 && too_small.older_end == -1);
  assert(std::fclose(file) == 0);
}

static void checkCursor() {
  HistoryCursor cursor{};
  assert(decodeHistoryCursor("ffffffff:2147483647", cursor));
  assert(cursor.session == 0xffffffffU && cursor.end == 2147483647L);
  assert(decodeHistoryCursor("00000000:1", cursor));
  assert(cursor.session == 0U && cursor.end == 1L);
  for (auto invalid : {"", "ffffffff:0", "ffffffff:01", "ffffffff:-1",
                       "ffffffff:2147483648", "FFFFFFFF:5", "../file:5",
                       "ffffffff:1x", "ffffffff:1:2"}) {
    assert(!decodeHistoryCursor(invalid, cursor));
    assert(cursor.session == 0U && cursor.end == 1L);
  }
}

static void checkCatalog() {
  HistoryCursor cursor{};
  assert(decodeHistoryCursor("00000000:latest", cursor));
  assert(cursor.selection == HistorySelection::Session && cursor.session == 0U && cursor.end == -1L);
  assert(decodeHistoryCursor("catalog:start", cursor));
  assert(cursor.selection == HistorySelection::Catalog && cursor.end == -1L);
  assert(!decodeHistoryCursor("catalog:../file", cursor));
  assert(!decodeHistoryCursor("catalog:FFFFFFFF", cursor));
  HistorySessionCatalog page{};
  for (std::uint32_t i = 100U; i > 0U; --i) {
    page.add(i - 1U, cursor);
    page.add(i - 1U, cursor);
  }
  assert(page.count == 32U && page.more && page.ids.front() == 0U && page.ids.back() == 31U);
  assert(decodeHistoryCursor("catalog:0000001f", cursor));
  page = {};
  for (std::uint32_t i = 100U; i > 0U; --i)
    page.add(i - 1U, cursor);
  assert(page.count == 32U && page.more && page.ids.front() == 32U && page.ids.back() == 63U);
  assert(decodeHistoryCursor("catalog:0000005f", cursor));
  page = {};
  for (std::uint32_t i = 100U; i > 0U; --i)
    page.add(i - 1U, cursor);
  assert(page.count == 4U && !page.more && page.ids.front() == 96U && page.ids[3] == 99U);
  std::uint32_t id = 0U;
  assert(decodeHistorySessionFile("ABCDEF12.JL", id) && id == 0xabcdef12U);
  assert(decodeHistorySessionFile("abcdef12.jl", id));
  assert(!decodeHistorySessionFile("../abcde.JL", id));
  assert(!decodeHistorySessionFile("abcdef12.txt", id));
  assert(!decodeHistorySessionFile("abcdef12.JL.bak", id));
}

int main() {
  checkPages();
  checkCatalog();
  checkCursor();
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
