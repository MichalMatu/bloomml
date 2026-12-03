#pragma once

#include "climate/output/transport/ShellyRpcTransaction.h"

#include <cstddef>

namespace growbox::app::output {

// Offline JSON-RPC codec for POST /rpc. No socket, credential or output owner.
// The caller must enforce trusted channel binding and the transport deadline.
constexpr std::size_t kShellyRpcMaxBody = 8192U;
bool encodeShellyRpc(const ShellyRpcRequest& request, char* buffer, std::size_t capacity) noexcept;
bool decodeShellyRpc(const ShellyRpcRequest& request, const char* json, std::size_t size,
                     ShellyRpcResponse& response) noexcept;

} // namespace growbox::app::output
