#pragma once

#include <cstdint>

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#else
#include <mutex>
#endif

namespace growbox::app::climate_io::runtime::admin {

struct SessionAdmission {
  std::uint64_t epoch{};
  std::uint64_t service{};
  std::uint64_t expires_ms{};
};

// Single authentication publisher, task-context readers. Publish after
// login/logout and session refresh. The reader supplies the live unique
// HTTPS service admission and monotonic clock. No tokens or passwords here.
class SessionAdmissionMailbox final {
public:
  void publish(SessionAdmission grant) noexcept {
    Guard guard(lock_);
    grant_ = grant;
  }

  std::uint64_t read(std::uint64_t service, std::uint64_t now_ms) const noexcept {
    Guard guard(lock_);
    return service != 0U && grant_.service == service && now_ms < grant_.expires_ms ? grant_.epoch
                                                                                    : 0U;
  }

private:
#ifdef ESP_PLATFORM
  using Lock = portMUX_TYPE;
  class Guard final {
  public:
    explicit Guard(Lock& lock) noexcept : lock_(lock) {
      portENTER_CRITICAL(&lock_);
    }
    ~Guard() {
      portEXIT_CRITICAL(&lock_);
    }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

  private:
    Lock& lock_;
  };
  mutable Lock lock_ = portMUX_INITIALIZER_UNLOCKED;
#else
  using Lock = std::mutex;
  using Guard = std::lock_guard<Lock>;
  mutable Lock lock_;
#endif
  SessionAdmission grant_{};
};

} // namespace growbox::app::climate_io::runtime::admin
