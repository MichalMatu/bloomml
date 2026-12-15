#pragma once

#include "climate/output/transport/ShellyRpcCodec.h"

#include <array>
#include <cstdint>

namespace growbox::app::climate_io::runtime {

struct ShellyReadOnlyLocation {
  std::array<std::uint8_t, 4U> ipv4{};
  output::ShellyChannel channel{};
};

inline bool validShellyReadOnlyLocation(const ShellyReadOnlyLocation& location) noexcept {
  const auto& ip = location.ipv4;
  const bool private_ip = ip[0] == 10U || (ip[0] == 172U && ip[1] >= 16U && ip[1] <= 31U) ||
                          (ip[0] == 192U && ip[1] == 168U);
  return private_ip && ip[3] != 0U && ip[3] != 255U && output::validShellyChannel(location.channel);
}

// Explicit, immutable channel allowlist shared by one mailbox and one HTTP
// buffer. A multi-channel device may share its IP and MAC, but aliases,
// conflicting identities and duplicate channels are rejected.
struct ShellyReadOnlyTargets {
  static constexpr std::size_t kCapacity = output::kShellyChannelCapacity;
  std::array<ShellyReadOnlyLocation, kCapacity> locations{};
  std::size_t count = 0U;

  static ShellyReadOnlyTargets single(ShellyReadOnlyLocation location) noexcept {
    ShellyReadOnlyTargets result{};
    result.locations[0] = location;
    result.count = 1U;
    return result;
  }

  bool valid() const noexcept {
    if (count == 0U || count > locations.size())
      return false;
    for (std::size_t i = 0; i < count; ++i) {
      const auto& a = locations[i];
      if (!validShellyReadOnlyLocation(a))
        return false;
      for (std::size_t j = 0; j < i; ++j) {
        const auto& b = locations[j];
        const bool same_mac = a.channel.mac == b.channel.mac;
        const bool same_ip = a.ipv4 == b.ipv4;
        if (same_mac != same_ip || (same_mac && a.channel.generation != b.channel.generation) ||
            output::sameShellyChannel(a.channel, b.channel))
          return false;
      }
    }
    return true;
  }

  const ShellyReadOnlyLocation* find(const output::ShellyChannel& channel) const noexcept {
    if (!valid())
      return nullptr;
    for (std::size_t i = 0; i < count; ++i)
      if (output::sameShellyChannel(locations[i].channel, channel))
        return &locations[i];
    return nullptr;
  }
};

// The existing diagnostic path defaults to read-only. Only the explicit
// maintenance composition may instantiate the switching mode.
enum class ShellyRpcAccess : std::uint8_t { ReadOnly, Maintenance };

inline bool allowedShellyRpc(const ShellyReadOnlyTargets& targets, ShellyRpcAccess access,
                             const output::ShellyRpcRequest& request) noexcept {
  if (output::isShellyDiscovery(request))
    return true;
  if (request.discovery_ip != std::array<std::uint8_t, 4U>{})
    return false;
  const auto* location = targets.find(request.target);
  return location && (request.method == output::ShellyRpcMethod::GetDeviceInfo ||
                      request.method == output::ShellyRpcMethod::GetStatus ||
                      (access == ShellyRpcAccess::Maintenance &&
                       request.method == output::ShellyRpcMethod::Set &&
                       location->channel.actuator && request.target.actuator));
}

// Redacted transport outcome; never includes address, body or credentials.
enum class ShellyReadOnlyHttpResult : std::uint8_t {
  Ok,
  InvalidRequest,
  ClientInitFailed,
  RequestSetupFailed,
  TransportFailed,
  HttpUnauthorized,
  HttpRejected,
  BodyOverflow,
  IncompleteBody,
  CleanupFailed,
  InvalidRpcReply
};

// One explicit, bounded set of private locations. Called only from a network worker;
// never call this blocking exchange from the climate or safety tick.
// The ESP-IDF socket timeout is not a whole-transaction deadline.
class ShellyReadOnlyHttp final {
public:
  explicit ShellyReadOnlyHttp(ShellyReadOnlyLocation location) noexcept
      : ShellyReadOnlyHttp(ShellyReadOnlyTargets::single(location)) {}
  explicit ShellyReadOnlyHttp(ShellyReadOnlyTargets targets,
                              ShellyRpcAccess access = ShellyRpcAccess::ReadOnly) noexcept
      : targets_(targets), access_(access) {}
  ShellyReadOnlyHttp(const ShellyReadOnlyHttp&) = delete;
  ShellyReadOnlyHttp& operator=(const ShellyReadOnlyHttp&) = delete;

  bool exchange(const output::ShellyRpcRequest& request,
                output::ShellyRpcResponse& response) noexcept {
    return exchangeDetailed(request, response) == ShellyReadOnlyHttpResult::Ok;
  }
  ShellyReadOnlyHttpResult exchangeDetailed(const output::ShellyRpcRequest& request,
                                            output::ShellyRpcResponse& response) noexcept;

private:
  friend class ShellyReadOnlyWorker;
  // The worker's single producer calls this only after mailbox drain.
  // No network exchange can be running or start before the next submission.
  void replaceTargets(const ShellyReadOnlyTargets& targets) noexcept {
    targets_ = targets.count ? targets : ShellyReadOnlyTargets{};
  }
  ShellyReadOnlyTargets targets_;
  const ShellyRpcAccess access_;
  std::array<char, output::kShellyRpcMaxBody> body_{};
};

} // namespace growbox::app::climate_io::runtime
