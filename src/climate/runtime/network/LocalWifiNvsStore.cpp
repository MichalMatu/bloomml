#include "climate/runtime/network/LocalWifiNvsStore.h"
#include "climate/runtime/network/RuntimeWifiProvisioning.h"

#include <algorithm>
#include <nvs.h>

namespace growbox::app::climate_io::runtime {
namespace {
constexpr char kNamespace[] = "gb_wifi";
constexpr char kProfileKey[] = "profile_v1";
constexpr char kInternetTimeKey[] = "time_v1";
// Separate versioned key deliberately retires the old generated setup password.
constexpr char kSetupKey[] = "setup_v2";
using Record = std::array<std::uint8_t, 100U>;

// Keep padding and platform-dependent size_t out of durable records.
struct PrivateRecord {
  Record bytes{};
  ~PrivateRecord() {
    auto* data = reinterpret_cast<volatile std::uint8_t*>(bytes.data());
    for (std::size_t i = 0; i < bytes.size(); ++i)
      data[i] = 0U;
  }
};

bool encode(LocalWifiMode mode, const RuntimeWifiConfig& config, Record& bytes) noexcept {
  bytes.fill(0U);
  bytes[0] = 1U;
  bytes[1] = static_cast<std::uint8_t>(mode);
  if (mode == LocalWifiMode::Ap)
    return true;
  if (!validLocalWifiMode(mode) || !validRuntimeWifiConfig(config))
    return false;
  bytes[2] = static_cast<std::uint8_t>(config.ssid_length);
  bytes[3] = static_cast<std::uint8_t>(config.password_length);
  std::copy_n(config.ssid.begin(), config.ssid_length, bytes.begin() + 4U);
  std::copy_n(config.password.begin(), config.password_length, bytes.begin() + 36U);
  return true;
}

bool decode(const Record& bytes, LocalWifiProfile& profile) noexcept {
  clearRuntimeWifiConfig(profile.station);
  profile.mode = LocalWifiMode::Ap;
  const auto mode = static_cast<LocalWifiMode>(bytes[1]);
  if (bytes[0] != 1U || !validLocalWifiMode(mode))
    return false;
  if (mode == LocalWifiMode::Ap)
    return std::all_of(bytes.begin() + 2U, bytes.end(), [](auto c) { return c == 0U; });
  auto& config = profile.station;
  config.ssid_length = bytes[2];
  config.password_length = bytes[3];
  std::copy_n(bytes.begin() + 4U, config.ssid.size(), config.ssid.begin());
  std::copy_n(bytes.begin() + 36U, config.password.size(), config.password.begin());
  PrivateRecord canonical;
  if (!encode(mode, config, canonical.bytes) || canonical.bytes != bytes) {
    clearRuntimeWifiConfig(config);
    return false;
  }
  profile.mode = mode;
  return true;
}

bool encodeSetup(const RuntimeWifiConfig& config, Record& bytes) noexcept {
  if (!validLocalSetupAp(config))
    return false;
  bytes.fill(0U);
  bytes[0] = 2U;
  bytes[1] = static_cast<std::uint8_t>(LocalWifiMode::ApSta);
  bytes[2] = static_cast<std::uint8_t>(config.ssid_length);
  bytes[3] = static_cast<std::uint8_t>(config.password_length);
  std::copy_n(config.ssid.begin(), config.ssid_length, bytes.begin() + 4U);
  std::copy_n(config.password.begin(), config.password_length, bytes.begin() + 36U);
  return true;
}

LocalWifiStoreResult read(const char* key, Record& bytes) noexcept {
  bytes.fill(0U);
  nvs_handle_t handle{};
  auto error = nvs_open(kNamespace, NVS_READONLY, &handle);
  if (error == ESP_ERR_NVS_NOT_FOUND)
    return LocalWifiStoreResult::Missing;
  if (error != ESP_OK)
    return LocalWifiStoreResult::Unavailable;
  std::size_t size = bytes.size();
  error = nvs_get_blob(handle, key, bytes.data(), &size);
  nvs_close(handle);
  if (error == ESP_ERR_NVS_NOT_FOUND)
    return LocalWifiStoreResult::Missing;
  if (error == ESP_ERR_NVS_INVALID_LENGTH || (error == ESP_OK && size != bytes.size()))
    return LocalWifiStoreResult::Invalid;
  return error == ESP_OK ? LocalWifiStoreResult::Ok : LocalWifiStoreResult::Unavailable;
}

LocalWifiStoreResult write(const char* key, const Record& bytes) noexcept {
  // Avoid rewriting unchanged credentials on reconnect. NVS supplies the
  // record integrity/power-loss semantics; verify actual readback on commit.
  PrivateRecord previous;
  const auto prior = read(key, previous.bytes);
  if (prior == LocalWifiStoreResult::Ok && previous.bytes == bytes)
    return LocalWifiStoreResult::Ok;
  if (prior == LocalWifiStoreResult::Unavailable)
    return prior;
  nvs_handle_t handle{};
  if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK)
    return LocalWifiStoreResult::Unavailable;
  auto error = nvs_set_blob(handle, key, bytes.data(), bytes.size());
  if (error == ESP_OK)
    error = nvs_commit(handle);
  nvs_close(handle);
  // Even a reported commit failure may have persisted the bytes. A transient
  // verification fault warrants bounded read-only retry, never another write.
  // Three attempts on the existing owner task, no additional tasks or heap.
  PrivateRecord verified;
  for (unsigned attempt = 0; attempt < 3U; ++attempt) {
    const auto observed = read(key, verified.bytes);
    if (observed == LocalWifiStoreResult::Ok && verified.bytes == bytes)
      return LocalWifiStoreResult::Ok;
    if ((prior == LocalWifiStoreResult::Ok && observed == LocalWifiStoreResult::Ok &&
         verified.bytes == previous.bytes) ||
        (prior == LocalWifiStoreResult::Missing && observed == LocalWifiStoreResult::Missing))
      return LocalWifiStoreResult::Unavailable;
    if (observed != LocalWifiStoreResult::Unavailable)
      return LocalWifiStoreResult::Indeterminate;
  }
  return LocalWifiStoreResult::Indeterminate;
}
} // namespace

LocalWifiStoreResult LocalWifiNvsStore::loadInternetTime(bool& enabled) noexcept {
  enabled = false;
  PrivateRecord record;
  const auto result = read(kInternetTimeKey, record.bytes);
  if (result == LocalWifiStoreResult::Missing) {
    enabled = true; // legacy/default behavior; no write on boot
    return result;
  }
  if (result != LocalWifiStoreResult::Ok)
    return result;
  if (record.bytes[0] != 1U || record.bytes[1] > 1U ||
      !std::all_of(record.bytes.begin() + 2U, record.bytes.end(), [](auto c) { return c == 0U; }))
    return LocalWifiStoreResult::Invalid;
  enabled = record.bytes[1] != 0U;
  return LocalWifiStoreResult::Ok;
}

LocalWifiStoreResult LocalWifiNvsStore::saveInternetTime(bool enabled) noexcept {
  PrivateRecord record;
  record.bytes[0] = 1U;
  record.bytes[1] = enabled ? 1U : 0U;
  return write(kInternetTimeKey, record.bytes);
}

LocalWifiStoreResult LocalWifiNvsStore::loadProfile(LocalWifiProfile& output) noexcept {
  clearRuntimeWifiConfig(output.station);
  output.mode = LocalWifiMode::Ap;
  PrivateRecord record;
  const auto result = read(kProfileKey, record.bytes);
  if (result != LocalWifiStoreResult::Ok)
    return result;
  return decode(record.bytes, output) ? LocalWifiStoreResult::Ok : LocalWifiStoreResult::Invalid;
}

LocalWifiStoreResult LocalWifiNvsStore::loadSetupAp(RuntimeWifiConfig& output) noexcept {
  clearRuntimeWifiConfig(output);
  PrivateRecord record;
  const auto result = read(kSetupKey, record.bytes);
  if (result != LocalWifiStoreResult::Ok)
    return result;
  RuntimeWifiConfig config{};
  config.ssid_length = record.bytes[2];
  config.password_length = record.bytes[3];
  std::copy_n(record.bytes.begin() + 4U, config.ssid.size(), config.ssid.begin());
  std::copy_n(record.bytes.begin() + 36U, config.password.size(), config.password.begin());
  PrivateRecord canonical;
  const bool valid = encodeSetup(config, canonical.bytes) && canonical.bytes == record.bytes;
  if (valid)
    output = config;
  clearRuntimeWifiConfig(config);
  return valid ? LocalWifiStoreResult::Ok : LocalWifiStoreResult::Invalid;
}

LocalWifiStoreResult LocalWifiNvsStore::saveProfile(const LocalWifiProfile& confirmed) noexcept {
  PrivateRecord record;
  if (!validLocalWifiProfile(confirmed) || !encode(confirmed.mode, confirmed.station, record.bytes))
    return LocalWifiStoreResult::Invalid;
  return write(kProfileKey, record.bytes);
}

LocalWifiStoreResult LocalWifiNvsStore::saveSetupAp(const RuntimeWifiConfig& config) noexcept {
  PrivateRecord record;
  if (!encodeSetup(config, record.bytes))
    return LocalWifiStoreResult::Invalid;
  return write(kSetupKey, record.bytes);
}
} // namespace growbox::app::climate_io::runtime
