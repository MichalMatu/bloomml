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

  HistoryReadResult read(char* destination, std::size_t capacity, std::uint64_t now,
                         HistoryCursor requested = {}) noexcept {
    if (!mutex_ || !destination || capacity < kPageBytes)
      return {};
    if (xSemaphoreTake(mutex_, 0U) != pdTRUE)
      return {};
    if (!(requested_ == requested)) {
      requested_ = requested;
      attempted_ = false;
      valid_ = false;
    }
    const auto generation = generation_.load(std::memory_order_acquire);
    const bool ready = valid_ && page_generation_ == generation && now >= captured_ms_ &&
                       now - captured_ms_ < kMaxAgeMs;
    HistoryReadResult result{};
    if (ready) {
      std::memcpy(destination, buffer_, page_.size);
      result = page_;
    }
    xSemaphoreGive(mutex_);
    return generation == generation_.load(std::memory_order_acquire) ? result : HistoryReadResult{};
  }

  template <typename Reader> void service(std::uint64_t now, Reader reader) noexcept {
    if (!mutex_)
      return;
    if (xSemaphoreTake(mutex_, 0U) != pdTRUE)
      return;
    const auto generation = generation_.load(std::memory_order_acquire);
    const bool due = !attempted_ || attempt_generation_ != generation || now < last_attempt_ms_ ||
                     now - last_attempt_ms_ >= kRefreshMs;
    if (!due) {
      xSemaphoreGive(mutex_);
      return;
    }
    attempted_ = true;
    attempt_generation_ = generation;
    last_attempt_ms_ = now;
    valid_ = false;
    const auto result = reader(buffer_, kPageBytes, requested_);
    if (result.pending) {
      // Incremental catalog scan resumes on the next idle storage cycle.
      attempted_ = false;
    } else if (result.ok && result.size <= kPageBytes) {
      page_ = result;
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
  HistoryCursor requested_{};
  HistoryReadResult page_{};
  bool valid_ = false;
  static constexpr std::uint64_t kRefreshMs = 10000U;
  bool attempted_ = false;
  std::uint64_t last_attempt_ms_ = 0U;
  std::uint32_t attempt_generation_ = 0U;
};

} // namespace growbox::app::climate_io::storage
