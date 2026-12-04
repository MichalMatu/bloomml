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

// One explicit, private network location. Called only from a network worker;
// never call this blocking exchange from the climate or safety tick.
// The ESP-IDF socket timeout is not a whole-transaction deadline.
class ShellyReadOnlyHttp final {
public:
  explicit ShellyReadOnlyHttp(ShellyReadOnlyLocation location) noexcept : location_(location) {}
  ShellyReadOnlyHttp(const ShellyReadOnlyHttp&) = delete;
  ShellyReadOnlyHttp& operator=(const ShellyReadOnlyHttp&) = delete;

  bool exchange(const output::ShellyRpcRequest& request,
                output::ShellyRpcResponse& response) noexcept {
    return exchangeDetailed(request, response) == ShellyReadOnlyHttpResult::Ok;
  }
  ShellyReadOnlyHttpResult exchangeDetailed(const output::ShellyRpcRequest& request,
                                            output::ShellyRpcResponse& response) noexcept;

private:
  const ShellyReadOnlyLocation location_;
  std::array<char, output::kShellyRpcMaxBody> body_{};
};

} // namespace growbox::app::climate_io::runtime
