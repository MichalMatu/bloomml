#pragma once

#include "climate/runtime/network/RuntimeWifiProvisioning.h"

#include <limits>

namespace growbox::app::climate_io::runtime {

enum class PrivateIngressResult : std::uint8_t { Consumed, Ready, Rejected, NotArmed };

// A deliberately one-shot private ingress, not a generic terminal command.
// The caller must route every byte to this object while it owns input,
// suppress all echo, erase UART scratch storage, and never fall through to
// the normal command parser on timeout or a malformed frame.
class RuntimeWifiPrivateIngress final {
public:
  RuntimeWifiPrivateIngress() = default;
  RuntimeWifiPrivateIngress(const RuntimeWifiPrivateIngress&) = delete;
  RuntimeWifiPrivateIngress& operator=(const RuntimeWifiPrivateIngress&) = delete;
  ~RuntimeWifiPrivateIngress() {
    erase();
  }

  bool arm(std::uint64_t now_ms) noexcept {
    constexpr std::uint64_t timeout_ms = 30000U;
    if (used_ || now_ms > std::numeric_limits<std::uint64_t>::max() - timeout_ms)
      return false;
    used_ = true;
    owns_input_ = true;
    deadline_ms_ = now_ms + timeout_ms;
    return true;
  }

  bool ownsInput() const noexcept {
    return owns_input_;
  }

  // Timeout erases accumulated bytes immediately, but input remains private
  // until the terminating LF. Thus late secret fragments are never echoed
  // or interpreted as ordinary commands.
  void tick(std::uint64_t now_ms) noexcept {
    if (owns_input_ && now_ms >= deadline_ms_) {
      erase();
      rejected_ = true;
    }
  }

  PrivateIngressResult consume(char byte, std::uint64_t now_ms,
                               RuntimeWifiConfig& config) noexcept {
    if (!owns_input_)
      return PrivateIngressResult::NotArmed;
    clearRuntimeWifiConfig(config);
    tick(now_ms);
    if (byte == '\n') {
      const bool valid = !rejected_ && decodeRuntimeWifiProvisioning(frame_.data(), size_, config);
      erase();
      owns_input_ = false;
      return valid ? PrivateIngressResult::Ready : PrivateIngressResult::Rejected;
    }
    if (rejected_)
      return PrivateIngressResult::Consumed;
    if (byte == '\r')
      return PrivateIngressResult::Consumed;
    if (size_ == frame_.size() || (byte != ' ' && provisioningHex(byte) < 0)) {
      erase();
      rejected_ = true;
      return PrivateIngressResult::Consumed;
    }
    frame_[size_++] = byte;
    return PrivateIngressResult::Consumed;
  }

private:
  void erase() noexcept {
    auto* bytes = reinterpret_cast<volatile unsigned char*>(frame_.data());
    for (std::size_t i = 0; i < frame_.size(); ++i)
      bytes[i] = 0U;
    size_ = 0U;
  }

  std::array<char, 191U> frame_{};
  std::size_t size_{};
  std::uint64_t deadline_ms_{};
  bool used_{};
  bool owns_input_{};
  bool rejected_{};
};

} // namespace growbox::app::climate_io::runtime
