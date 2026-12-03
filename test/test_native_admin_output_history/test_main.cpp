#include "climate/runtime/admin/OutputHistory.h"

#include <cstdlib>

using namespace growbox::app::output;
using namespace growbox::app::climate_io::runtime::admin;

namespace {

void check(bool condition) {
  if (!condition)
    std::abort();
}

void testHistory() {
  OutputStateStore store;
  check(!captureOutputHistory(store, 0U).available);
  check(store.configure({1U, 2U, 3U, 4U, 5U, 6U, 7U}, 7U));
  check(store.entryAt(7U) == nullptr);
  auto history = captureOutputHistory(store, 0U);
  check(history.available && history.count == 7U);
  check(!history.entries[0].has_attempt && !history.entries[0].has_success);
  check(history.entries[6].endpoint == 7U);

  check(store.restoreLastSuccessfulCommand(1U, BinaryOutputState::On));
  history = captureOutputHistory(store, 0U);
  check(history.entries[0].restored && history.entries[0].has_success);
  check(history.entries[0].successful_state == BinaryOutputState::On);
  check(!history.entries[0].physical.has_independent_feedback);

  OutputCommand command{};
  command.endpoint = 1U;
  command.state = BinaryOutputState::Off;
  command.source = OutputSource::Climate;
  check(store.recordAttempt(command, 0U, {TransportStatus::Completed, TransportError::None}));
  history = captureOutputHistory(store, 0U);
  check(history.entries[0].has_success && !history.entries[0].restored);
  check(history.entries[0].successful_ms == 0U);
  check(!history.entries[0].physical.has_independent_feedback);

  command.state = BinaryOutputState::On;
  check(store.recordAttempt(command, 1U, {TransportStatus::Failed, TransportError::IoFailure}));
  check(!captureOutputHistory(store, 0U).available);
  check(store.recordPhysicalObservation(1U, PhysicalOutputState::Off, 2U));
  history = captureOutputHistory(store, 2U);
  check(history.available && history.entries[0].attempted_ms == 1U);
  check(history.entries[0].transport.status == TransportStatus::Failed);
  check(history.entries[0].successful_state == BinaryOutputState::Off);
  check(history.entries[0].physical.has_independent_feedback);
  check(history.entries[0].physical.observed_ms == 2U);
  check(history.entries[0].physical.state == PhysicalOutputState::Off);
  store.resetRuntimeTruth();
  history = captureOutputHistory(store, 3U);
  check(history.available && !history.entries[0].has_success);
}

} // namespace

int main() {
  testHistory();
}
