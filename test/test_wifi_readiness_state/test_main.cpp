#include "climate/runtime/network/WifiReadinessState.h"

#include <cstdlib>
#include <thread>

using namespace growbox::app::climate_io::runtime;

namespace {
void check(bool value) {
  if (!value)
    std::abort();
}
} // namespace

int main() {
  WifiReadinessState state;
  check(!state.read().ready && state.read().generation == 0U);
  state.observe(false);
  check(state.read().generation == 0U);
  state.observe(true);
  check(state.read().ready && state.read().generation == 1U);
  state.observe(true);
  check(state.read().generation == 1U);
  state.observe(false);
  state.observe(true);
  check(state.read().ready && state.read().generation == 3U);
  std::thread writer([&] {
    for (unsigned i = 0; i < 10000U; ++i) {
      state.observe(false);
      state.observe(true);
    }
  });
  std::uint32_t last = 0U;
  for (unsigned i = 0; i < 20000U; ++i) {
    const auto sample = state.read();
    check(sample.generation >= last);
    check(sample.ready == ((sample.generation & 1U) != 0U));
    last = sample.generation;
  }
  writer.join();
  check(state.read().generation == 20003U);
}
