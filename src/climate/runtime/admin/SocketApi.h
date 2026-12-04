#pragma once

#include "climate/output/OutputTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class SocketTransport : std::uint8_t { Shelly, Rf433 };
enum class SocketSignal : std::uint8_t { None, Sent, Observed };
enum class SocketOperation : std::uint8_t { Idle, Pending, Completed, Failed };
enum class SocketApiResult : std::uint8_t { Ok, Accepted, Invalid, NotReady, Busy, EncodingFailed };

struct SocketRequest {
  std::uint64_t sequence = 0U;
  output::OutputEndpointId endpoint = output::kInvalidOutputEndpoint;
  output::BinaryOutputState state = output::BinaryOutputState::Off;
  SocketTransport transport = SocketTransport::Shelly;
};

// Single serialized commissioning-owner state, not the HTTP task's state.
// IDs describe installed physical sockets independently of climate roles.
// No transport calls, automatic authority, persistence, or network listener.
class SocketApi final {
public:
  static constexpr std::size_t kCapacity = 32U;
  static constexpr std::size_t kTextBytes = 64U;
  static constexpr std::size_t kBodyBytes = 512U;
  static constexpr std::size_t kResponseBytes = 16384U;

  bool add(output::OutputEndpointId endpoint, std::string_view id, SocketTransport transport,
           std::string_view name = {}) noexcept;
  bool empty() const noexcept {
    return count_ == 0U;
  }
  bool setReady(output::OutputEndpointId endpoint, bool ready) noexcept;
  void revokeAll() noexcept;
  template <typename Ready> void refreshReadiness(const Ready& ready) noexcept {
    for (std::size_t i = 0U; i < count_; ++i) {
      const auto& entry = entries_[i];
      (void)setReady(entry.endpoint, ready(entry.endpoint, entry.transport));
    }
  }
  bool reportRelay(output::OutputEndpointId endpoint, output::PhysicalOutputState state) noexcept;
  template <typename Read> void projectShellyRelays(const Read& read) noexcept {
    for (std::size_t i = 0U; i < count_; ++i) {
      auto& entry = entries_[i];
      if (entry.transport == SocketTransport::Shelly && entry.ready &&
          !(busy_ && pending_.endpoint == entry.endpoint))
        (void)reportRelay(entry.endpoint, read(entry.endpoint));
    }
  }

  // Separate read-only projection of fresh, authenticated probe evidence.
  // A reported relay does not grant switching readiness or command authority.
  // Caller must supply Unknown if evidence is stale or admission is absent.
  template <typename Read> void projectReadOnlyShellyRelays(const Read& read) noexcept {
    using Physical = output::PhysicalOutputState;
    for (std::size_t i = 0U; i < count_; ++i) {
      auto& entry = entries_[i];
      if (entry.transport == SocketTransport::Shelly &&
          !(busy_ && pending_.endpoint == entry.endpoint)) {
        const auto state = read(entry.endpoint);
        entry.relay = state == Physical::On || state == Physical::Off ? state : Physical::Unknown;
      }
    }
  }

  // POST reserves one request only. The existing maintenance owner must take
  // it, independently admit it, and report actual completion. Until then the
  // entire inventory has switch_ready=false. No optimistic relay state.
  bool take(SocketRequest& request) noexcept;
  // Recheck the same taken request before every maintenance owner poll.
  bool authorized(const SocketRequest& request) const noexcept;
  bool complete(const SocketRequest& request, bool success,
                output::PhysicalOutputState relay = output::PhysicalOutputState::Unknown,
                SocketSignal signal = SocketSignal::None) noexcept;

  // These methods run on the serialized owner, after authentication. HTTP
  // transport must supply the bounded body, then marshal work to this owner.
  SocketApiResult handle(std::string_view method, std::string_view body, char* response,
                         std::size_t capacity) noexcept;
  std::size_t encode(char* response, std::size_t capacity) const noexcept;
  bool takeRefresh() noexcept {
    const bool requested = refresh_requested_;
    refresh_requested_ = false;
    return requested;
  }

private:
  struct Entry {
    output::OutputEndpointId endpoint = output::kInvalidOutputEndpoint;
    std::array<char, kTextBytes + 1U> id{};
    std::array<char, kTextBytes + 1U> name{};
    SocketTransport transport = SocketTransport::Shelly;
    bool ready = false;
    output::PhysicalOutputState relay = output::PhysicalOutputState::Unknown;
    output::PhysicalOutputState last = output::PhysicalOutputState::Unknown;
    SocketSignal signal = SocketSignal::None;
    SocketOperation operation = SocketOperation::Idle;
  };

  Entry* find(output::OutputEndpointId endpoint) noexcept;
  Entry* find(std::string_view id) noexcept;
  std::array<Entry, kCapacity> entries_{};
  std::size_t count_ = 0U;
  SocketRequest pending_{};
  std::uint64_t sequence_ = 0U;
  bool busy_ = false;
  bool taken_ = false;
  bool pending_revoked_ = false;
  bool refresh_requested_ = false;
};

} // namespace growbox::app::climate_io::runtime::admin
