#pragma once

#include "climate/runtime/admin/MeasurementView.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace growbox::app::climate_io::runtime::admin {

// Caller-owned bounded buffer. No allocation, no I/O, no partial result on
// failure. Only fixed JSON punctuation, checked numbers and ASCII tokens.
class StatusJsonWriter final {
public:
  StatusJsonWriter(char* buffer, std::size_t capacity) noexcept
      : buffer_(buffer), capacity_(capacity), valid_(buffer != nullptr && capacity > 0U) {
    if (valid_)
      buffer_[0] = '\0';
  }

  bool valid() const noexcept {
    return valid_;
  }
  std::size_t size() const noexcept {
    return valid_ ? used_ : 0U;
  }

  void reject() noexcept {
    valid_ = false;
    used_ = 0U;
    if (buffer_ != nullptr && capacity_ > 0U)
      buffer_[0] = '\0';
  }

  void raw(const char* literal) noexcept {
    if (!valid_)
      return;
    if (literal == nullptr) {
      reject();
      return;
    }
    const auto length = std::strlen(literal);
    if (length >= capacity_ - used_) {
      reject();
      return;
    }
    std::memcpy(buffer_ + used_, literal, length + 1U);
    used_ += length;
  }

  void token(const char* value) noexcept {
    if (value == nullptr || *value == '\0') {
      reject();
      return;
    }
    for (const char* p = value; *p != '\0'; ++p) {
      if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_' ||
            *p == '-' || *p == '.')) {
        reject();
        return;
      }
    }
    raw("\"");
    raw(value);
    raw("\"");
  }

  void key(const char* name) noexcept {
    token(name);
    raw(":");
  }

  void boolean(bool value) noexcept {
    raw(value ? "true" : "false");
  }

  void null() noexcept {
    raw("null");
  }

  void integer(std::uint64_t value) noexcept {
    if (value > kMaxWireInteger) {
      reject();
      return;
    }
    char text[24]{};
    const int length = std::snprintf(text, sizeof(text), "%llu",
                                     static_cast<unsigned long long>(value));
    if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(text)) {
      reject();
      return;
    }
    raw(text);
  }

  void bootId(std::uint64_t value) noexcept {
    char text[17]{};
    const int length = std::snprintf(text, sizeof(text), "%016llx",
                                     static_cast<unsigned long long>(value));
    if (value == 0U || length != 16) {
      reject();
      return;
    }
    token(text);
  }

  void number(float value) noexcept {
    if (!std::isfinite(value)) {
      reject();
      return;
    }
    char text[32]{};
    const int length = std::snprintf(text, sizeof(text), "%.9g", static_cast<double>(value));
    if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(text)) {
      reject();
      return;
    }
    // Reject locale-specific decimal punctuation, rather than emit invalid JSON.
    for (const char* p = text; *p != '\0'; ++p) {
      if (!((*p >= '0' && *p <= '9') || *p == '.' || *p == '-' || *p == '+' || *p == 'e')) {
        reject();
        return;
      }
    }
    raw(text);
  }

  void level(float value) noexcept {
    if (value < 0.0F || value > 1.0F) {
      reject();
      return;
    }
    number(value);
  }

private:
  char* buffer_;
  std::size_t capacity_;
  std::size_t used_ = 0U;
  bool valid_;
};

} // namespace growbox::app::climate_io::runtime::admin
