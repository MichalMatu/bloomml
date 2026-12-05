#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace growbox::app::climate_io::runtime {
enum class LocalScanState : std::uint8_t { Idle, Pending, Ready, Failed };
struct LocalScanNetwork {
  std::array<std::uint8_t, 32U> ssid{};
  std::uint8_t length{};
  std::int8_t rssi{};
  bool supported{};
};
struct LocalScanResult {
  LocalScanState state{LocalScanState::Idle};
  std::uint8_t count{};
  std::array<LocalScanNetwork, 12U> networks{};
};
inline const char* localScanStateName(LocalScanState state) noexcept {
  switch (state) {
  case LocalScanState::Idle:
    return "idle";
  case LocalScanState::Pending:
    return "pending";
  case LocalScanState::Ready:
    return "ready";
  case LocalScanState::Failed:
    return "failed";
  }
  return "failed";
}
} // namespace growbox::app::climate_io::runtime
