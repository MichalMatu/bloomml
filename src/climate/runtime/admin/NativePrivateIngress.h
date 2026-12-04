#pragma once

#include "climate/runtime/admin/NativePrivateMaterial.h"

#include <limits>

namespace growbox::app::climate_io::runtime::admin {

enum class NativePrivateState : std::uint8_t { Idle, Receiving, Ready, Rejected };

// Single-use private boot ingress. A two-byte big-endian length prefixes the
// existing BLM1 frame. Feed only from an explicitly armed, no-echo USB owner.
// No parser fallthrough after any failure. The firmware-lifetime owner must
// keep the receiver alive while the accepted certificate/key views are used.
class NativePrivateIngress final {
public:
  NativePrivateIngress() = default;
  NativePrivateIngress(const NativePrivateIngress&) = delete;
  NativePrivateIngress& operator=(const NativePrivateIngress&) = delete;
  ~NativePrivateIngress() {
    discard();
  }

  bool arm(std::uint64_t now) noexcept {
    constexpr std::uint64_t timeout_ms = 30000U;
    if (state_ != NativePrivateState::Idle ||
        now > std::numeric_limits<std::uint64_t>::max() - timeout_ms)
      return false;
    last_ms_ = now;
    deadline_ = now + timeout_ms;
    state_ = NativePrivateState::Receiving;
    return true;
  }

  NativePrivateState state() const noexcept {
    return state_;
  }

  void tick(std::uint64_t now) noexcept {
    if (state_ != NativePrivateState::Receiving)
      return;
    if (now < last_ms_ || now >= deadline_)
      discard();
    else
      last_ms_ = now;
  }

  // Supply an entire received batch; an excess byte in the same batch
  // rejects the frame. Subsequent bytes must remain private and be dropped
  // by the boot ingress owner, never forwarded to the command console.
  NativePrivateState consume(std::string_view bytes, std::uint64_t now) noexcept {
    tick(now);
    if (state_ != NativePrivateState::Receiving)
      return state_;
    for (char c : bytes) {
      if (prefix_bytes_ < 2U) {
        expected_ = expected_ * 256U + static_cast<std::uint8_t>(c);
        if (++prefix_bytes_ == 2U &&
            (expected_ < kNativePrivateMinFrameBytes || expected_ > frame_.size())) {
          discard();
          break;
        }
      } else {
        if (received_ == expected_) {
          discard();
          break;
        }
        frame_[received_++] = c;
      }
    }
    if (state_ == NativePrivateState::Receiving && prefix_bytes_ == 2U &&
        received_ == expected_) {
      if (decodeNativePrivateMaterial({frame_.data(), received_}, material_))
        state_ = NativePrivateState::Ready;
      else
        discard();
    }
    return state_;
  }

  const NativePrivateMaterialView* material() const noexcept {
    return state_ == NativePrivateState::Ready ? &material_ : nullptr;
  }

  // Permanent rejection for this boot. Only call after all consumers have
  // relinquished accepted views; caller must also wipe its UART scratch.
  void discard() noexcept {
    clearNativePrivateMaterial(material_);
    auto* bytes = reinterpret_cast<volatile unsigned char*>(frame_.data());
    for (std::size_t i = 0U; i < frame_.size(); ++i)
      bytes[i] = 0U;
    received_ = 0U;
    expected_ = 0U;
    prefix_bytes_ = 0U;
    state_ = NativePrivateState::Rejected;
  }

private:
  std::array<char, kNativePrivateMaxFrameBytes> frame_{};
  NativePrivateMaterialView material_{};
  std::size_t received_{};
  std::size_t expected_{};
  unsigned prefix_bytes_{};
  std::uint64_t last_ms_{};
  std::uint64_t deadline_{};
  NativePrivateState state_{NativePrivateState::Idle};
};

} // namespace growbox::app::climate_io::runtime::admin
