#include "climate/runtime/admin/HealthEvidence.h"

#include <cstdlib>

using namespace growbox::app::climate_io;
using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool condition) {
  if (!condition)
    std::abort();
}

void testHealth() {
  check(projectWifi(false, false, 1U).state == WifiEvidenceState::Unknown);
  check(projectWifi(true, false, 2U).state == WifiEvidenceState::Disconnected);
  check(projectWifi(true, true, 3U).state == WifiEvidenceState::IpReady);
  storage::Stage27StorageStatus sd{};
  sd.sd_mounted = true;
  sd.active_backend = storage::Stage27StorageBackendKind::Sd;
  auto storage = projectStorage(sd, 10U);
  check(storage.available && storage.sd_mounted && !storage.has_write);
  sd.last_write_ms = 10U;
  sd.write_errors = 2U;
  storage = projectStorage(sd, 20U);
  check(storage.has_write && storage.last_write_ms == 10U && storage.write_errors == 2U);
  check(!projectStorage(sd, 9U).available);

  runtime::profile::IpoProfileReadback profile{};
  profile.stored_record_valid = true;
  profile.stored_generation = 7U;
  auto active = projectProfile(profile, 10U);
  check(active.active_origin == ProfileOrigin::Unknown);
  check(!active.active_generation_known && active.stored_generation == 7U);
  check(!active.activation_admitted);
  profile.runtime_valid = true;
  profile.active_ram_generation = 1U;
  active = projectProfile(profile, 11U);
  check(active.active_origin == ProfileOrigin::BuiltinMint);
  check(active.active_generation == 1U && active.stored_generation == 7U);
  profile.active_is_neutral_ram = true;
  check(projectProfile(profile, 12U).active_origin == ProfileOrigin::Unknown);
  profile.active_is_builtin_mint = false;
  check(projectProfile(profile, 13U).active_origin == ProfileOrigin::NeutralRam);
  profile.active_is_neutral_ram = false;
  check(projectProfile(profile, 14U).active_origin == ProfileOrigin::Unknown);
}
} // namespace

int main() {
  testHealth();
}
