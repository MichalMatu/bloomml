#pragma once

#include "climate/input/ble/BleClimateState.h"
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/input/ble/BleDiscoveryRegistry.h"
#endif

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

struct ble_gap_event;

namespace growbox::app::climate_io::native {

class BleClimateScanner {
public:
  BleClimateScanner() = default;
  ~BleClimateScanner();

  bool begin(const char* tp357_inside_mac, const char* xiaomi_nearby_mac) noexcept;
  bool sampleTp357(std::uint64_t monotonic_ms, BleClimateReading& output) const noexcept;
  // Strict live safety observation: take the current monotonic time under
  // the same lock as BLE ingest, never select an earlier frame's sample.
  bool sampleLiveTp357(std::uint64_t frame_ms, BleClimateReading& output) const noexcept;
  bool sampleXiaomi(std::uint64_t monotonic_ms, BleClimateReading& output) const noexcept;
  bool sampleFrameTp357(std::uint64_t monotonic_ms, BleClimateReading& output) const noexcept;
  bool sampleFrameXiaomi(std::uint64_t monotonic_ms, BleClimateReading& output) const noexcept;
  // Read both diagnostic measurements and their counters under one lock.
  // On failure output is empty, with neither sample marked valid.
  bool readDiagnostics(std::uint64_t monotonic_ms,
                       BleClimateDiagnosticSnapshot& output) const noexcept;

#ifdef BLOOMML_LOCAL_HTTP
  bool readDiscovery(BleDiscoverySnapshot& output) const noexcept;
#endif

  bool configured() const noexcept {
    return configured_;
  }
  bool scanning() const noexcept {
    return scanning_.load(std::memory_order_relaxed);
  }

  std::uint64_t tp357LastPacketSeenMs() const noexcept;
  std::uint64_t tp357LastValidMeasurementMs() const noexcept;
  std::uint64_t xiaomiLastPacketSeenMs() const noexcept;
  std::uint64_t xiaomiLastValidMeasurementMs() const noexcept;

  std::uint32_t tp357PacketCount() const noexcept;
  std::uint32_t tp357AcceptedCount() const noexcept;
  std::uint32_t tp357RejectedCount() const noexcept;
  std::uint32_t xiaomiPacketCount() const noexcept;
  std::uint32_t xiaomiAcceptedCount() const noexcept;
  std::uint32_t xiaomiRejectedCount() const noexcept;

  std::uint32_t scanStartCount() const noexcept {
    return scan_start_count_.load(std::memory_order_relaxed);
  }
  std::uint32_t scanStartErrorCount() const noexcept {
    return scan_start_error_count_.load(std::memory_order_relaxed);
  }
  std::uint32_t scanRestartCount() const noexcept {
    return scan_restart_count_.load(std::memory_order_relaxed);
  }
  std::uint32_t scanCompleteCount() const noexcept {
    return scan_complete_count_.load(std::memory_order_relaxed);
  }
  std::uint32_t advertisementLockDropCount() const noexcept {
    return advertisement_lock_drop_count_.load(std::memory_order_relaxed);
  }

private:
  static int gapEvent(struct ble_gap_event* event, void* context);
  static void hostTask(void* parameter);
  static void onSync();

  void handleAdvertisement(const std::uint8_t* address, const std::uint8_t* data,
                           std::size_t size) noexcept;
  bool startScan() noexcept;

  mutable SemaphoreHandle_t mutex_ = nullptr;
  BleClimateState state_{};
#ifdef BLOOMML_LOCAL_HTTP
  // Separate nonblocking observer guard; never extend the control-state guard.
  SemaphoreHandle_t discovery_mutex_ = nullptr;
  BleDiscoveryRegistry discovery_{};
  std::atomic<std::uint32_t> discovery_lock_drops_{0U};
  std::atomic<std::uint32_t> advertisement_count_{0U};
  std::atomic<std::uint32_t> non_target_count_{0U};
#endif
  bool configured_ = false;
  std::atomic_bool scanning_{false};
  std::atomic<std::uint32_t> scan_start_count_{0U};
  std::atomic<std::uint32_t> scan_start_error_count_{0U};
  std::atomic<std::uint32_t> scan_restart_count_{0U};
  std::atomic<std::uint32_t> scan_complete_count_{0U};
  std::atomic<std::uint32_t> advertisement_lock_drop_count_{0U};
};

} // namespace growbox::app::climate_io::native
