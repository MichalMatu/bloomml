#pragma once

#include "climate/storage/CompleteLogTail.h"

#include <atomic>
#include <cstdint>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace growbox::app::climate_io::storage {

// One optional PSRAM page, one coalesced request. SD I/O belongs to the
// existing logger task. HTTP never opens a file or waits for the worker.
class HistoryReadMailbox final {
public:
  static constexpr std::size_t kPageBytes = 16384U;
  static constexpr std::uint64_t kMaxAgeMs = 15000U;

  bool begin() noexcept {
    if (buffer_)
      return true;
    buffer_ = static_cast<char*>(heap_caps_malloc(kPageBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!buffer_)
      return false;
    mutex_ = xSemaphoreCreateMutexStatic(&mutex_storage_);
    if (!mutex_) {
      heap_caps_free(buffer_);
      buffer_ = nullptr;
      return false;
    }
    return true;
  }

  void invalidate() noexcept {
    generation_.fetch_add(1U, std::memory_order_acq_rel);
  }

  LogTailResult read(char* destination, std::size_t capacity, std::uint64_t now) noexcept {
    if (!mutex_ || !destination || capacity < kPageBytes)
      return {};
    if (xSemaphoreTake(mutex_, 0U) != pdTRUE)
      return {};
    const auto generation = generation_.load(std::memory_order_acquire);
    const bool ready = valid_ && page_generation_ == generation && now >= captured_ms_ &&
                       now - captured_ms_ < kMaxAgeMs;
    LogTailResult result{};
    if (ready) {
      std::memcpy(destination, buffer_, size_);
      result = {true, size_};
    } else {
      requested_.store(true, std::memory_order_release);
    }
    xSemaphoreGive(mutex_);
    return generation == generation_.load(std::memory_order_acquire) ? result : LogTailResult{};
  }

  template <typename Reader> void service(std::uint64_t now, Reader reader) noexcept {
    if (!mutex_ || !requested_.exchange(false, std::memory_order_acq_rel))
      return;
    if (xSemaphoreTake(mutex_, 0U) != pdTRUE) {
      requested_.store(true, std::memory_order_release);
      return;
    }
    valid_ = false;
    const auto generation = generation_.load(std::memory_order_acquire);
    const auto result = reader(buffer_, kPageBytes);
    if (result.ok && result.size <= kPageBytes) {
      size_ = result.size;
      captured_ms_ = now;
      page_generation_ = generation;
      valid_ = true;
    }
    xSemaphoreGive(mutex_);
  }

private:
  char* buffer_ = nullptr;
  StaticSemaphore_t mutex_storage_{};
  SemaphoreHandle_t mutex_ = nullptr;
  std::atomic<bool> requested_{false};
  std::atomic<std::uint32_t> generation_{0U};
  std::uint32_t page_generation_ = 0U;
  std::uint64_t captured_ms_ = 0U;
  std::size_t size_ = 0U;
  bool valid_ = false;
};

} // namespace growbox::app::climate_io::storage
