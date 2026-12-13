#pragma once

#include "climate/storage/CompleteLogTail.h"

#include <atomic>
#include <cstdint>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace growbox::app::climate_io::storage {

// One optional bounded PSRAM page, refreshed by the existing logger task.
// HTTP only copies a fresh snapshot; it never opens a file or waits.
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
    }
    xSemaphoreGive(mutex_);
    return generation == generation_.load(std::memory_order_acquire) ? result : LogTailResult{};
  }

  template <typename Reader> void service(std::uint64_t now, Reader reader) noexcept {
    if (!mutex_)
      return;
    const auto generation = generation_.load(std::memory_order_acquire);
    const bool due = !attempted_ || attempt_generation_ != generation || now < last_attempt_ms_ ||
                     now - last_attempt_ms_ >= kRefreshMs;
    if (!due)
      return;
    if (xSemaphoreTake(mutex_, 0U) != pdTRUE)
      return;
    attempted_ = true;
    attempt_generation_ = generation;
    last_attempt_ms_ = now;
    valid_ = false;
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
  std::atomic<std::uint32_t> generation_{0U};
  std::uint32_t page_generation_ = 0U;
  std::uint64_t captured_ms_ = 0U;
  std::size_t size_ = 0U;
  bool valid_ = false;
  static constexpr std::uint64_t kRefreshMs = 10000U;
  bool attempted_ = false;
  std::uint64_t last_attempt_ms_ = 0U;
  std::uint32_t attempt_generation_ = 0U;
};

} // namespace growbox::app::climate_io::storage
