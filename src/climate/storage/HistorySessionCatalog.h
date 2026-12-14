#pragma once

#include "climate/storage/CompleteLogTail.h"

#include <algorithm>
#include <array>

namespace growbox::app::climate_io::storage {

inline bool decodeHistorySessionFile(std::string_view name, std::uint32_t& id) noexcept {
  if (name.size() != 11U ||
      (name.substr(8U) != ".JL" && name.substr(8U) != ".jl"))
    return false;
  return decodeHistorySessionId(name.substr(0U, 8U), id, true);
}

// Collect the first 32 distinct IDs above the exclusive lower bound. Directory
// enumeration order does not matter; no implied chronology, unbounded list,
// or global index. The worker feeds a bounded batch of names each cycle.
struct HistorySessionCatalog {
  static constexpr std::size_t kPageIds = 32U;
  std::array<std::uint32_t, kPageIds> ids{};
  std::size_t count = 0U;
  bool more = false;

  void add(std::uint32_t id, const HistoryCursor& cursor) noexcept {
    if (cursor.end == 0L && id <= cursor.session)
      return;
    auto last = ids.begin() + count;
    auto at = std::lower_bound(ids.begin(), last, id);
    if (at != last && *at == id)
      return;
    if (count == ids.size()) {
      more = true;
      if (at == last)
        return;
      std::move_backward(at, last - 1, last);
    } else {
      std::move_backward(at, last, last + 1);
      ++count;
    }
    *at = id;
  }
};

} // namespace growbox::app::climate_io::storage
