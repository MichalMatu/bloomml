#include "climate/runtime/admin/LocalSessionOwner.h"

#include <cassert>

using namespace growbox::app::climate_io::runtime::admin;

// Deterministic host fixture only, not a production crypto backend.
struct FakeBackend {
  bool valid = true;
  bool random_ok = true;
  std::uint8_t next = 1U;
  unsigned attempts = 0U;
  LoginObservation* disconnect = nullptr;

  bool verify(std::string_view) noexcept {
    ++attempts;
    if (disconnect != nullptr)
      disconnect->admission = 0U;
    return valid;
  }
  bool generate(LocalSessionToken& token) noexcept {
    token.fill(next);
    return random_ok;
  }
  bool equal(const LocalSessionToken& a, const LocalSessionToken& b) noexcept {
    return a == b;
  }
  void clear(LocalSessionToken& token) noexcept {
    token.fill(0U);
  }
};

int main() {
  FakeBackend backend;
  LocalSessionOwner<FakeBackend> owner(backend);
  LoginObservation observation{0U, 1U};
  const auto read = [&]() { return observation; };
  LocalSessionToken first{}, second{}, empty{};
  SessionAdmissionMailbox admission;
  assert(!owner.authorize(empty, read));
  assert(owner.sessionEpoch(observation) == 0U);
  assert(owner.login("fixture", read, first));
  assert(first != empty && owner.authorize(first, read));
  admission.publish(owner.sessionAdmission(observation));
  assert(admission.read(1U, 0U) == 1U);
  assert(admission.read(2U, 0U) == 0U);
  assert(admission.read(1U, LocalLoginPolicy::kSessionLifetimeMs) == 0U);
  assert(owner.sessionEpoch(observation) == 1U);
  assert(!owner.login("fixture", read, second));
  assert(second == empty && backend.attempts == 1U);
  observation.now_ms = 2000U;
  backend.valid = false;
  assert(!owner.login("fixture", read, second));
  assert(owner.authorize(first, read));
  observation.now_ms = 4000U;
  backend.valid = true;
  backend.random_ok = false;
  assert(!owner.login("fixture", read, second));
  assert(owner.authorize(first, read));
  observation.now_ms = 6000U;
  backend.random_ok = true;
  assert(!owner.login("fixture", read, second)); // repeated token
  assert(owner.sessionEpoch(observation) == 1U);
  observation.now_ms = 8000U;
  backend.next = 2U;
  assert(owner.login("fixture", read, second));
  assert(!owner.authorize(first, read));
  assert(owner.authorize(second, read));
  assert(owner.sessionEpoch(observation) == 2U);
  admission.publish(owner.sessionAdmission(observation));
  assert(admission.read(1U, 8000U) == 2U);
  assert(admission.read(1U, 8000U + LocalLoginPolicy::kSessionLifetimeMs) == 0U);
  observation.now_ms = 8000U + LocalLoginPolicy::kSessionLifetimeMs;
  assert(!owner.authorize(second, read));
  assert(owner.sessionEpoch(observation) == 0U);
  backend.next = 3U;
  assert(owner.login("fixture", read, first));
  assert(owner.sessionEpoch(observation) == 3U);
  observation.admission = 2U;
  assert(!owner.authorize(first, read));
  assert(owner.sessionEpoch(observation) == 0U);
  observation.now_ms += 2000U;
  backend.disconnect = &observation;
  assert(!owner.login("fixture", read, second));
  assert(second == empty);
  backend.disconnect = nullptr;
  observation.now_ms += 2000U;
  observation.admission = 2U;
  assert(!owner.login("fixture", read, second)); // old admission cannot reopen
  observation.admission = 3U;
  assert(owner.login("fixture", read, second));
  assert(owner.sessionEpoch(observation) == 4U);
  owner.revoke();
  admission.publish(owner.sessionAdmission(observation));
  assert(admission.read(observation.admission, observation.now_ms) == 0U);
  assert(!owner.authorize(second, read));
  assert(owner.sessionEpoch(observation) == 0U);
}
