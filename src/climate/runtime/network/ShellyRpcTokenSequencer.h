#pragma once

#include "climate/output/transport/ShellyRpcTransaction.h"

namespace growbox::app::climate_io::runtime {

// One serialized port translates independent logical transaction tokens into
// a single strictly increasing wire namespace. Cancelled IDs are never
// reused. A stale response must not be relabelled as the current request.
class ShellyRpcTokenSequencer final {
public:
  bool reserve(const output::ShellyRpcRequest& logical,
               output::ShellyRpcRequest& wire) noexcept {
    wire = {};
    if (pending_ || logical.token == 0U || logical.token > output::kShellyRpcMaxToken ||
        next_ == output::kShellyRpcMaxToken)
      return false;
    logical_ = logical;
    wire = logical;
    wire.token = ++next_;
    pending_ = true;
    return true;
  }

  bool complete(output::ShellyRpcResponse& response) noexcept {
    if (!pending_)
      return false;
    pending_ = false;
    if (response.token != next_ || response.method != logical_.method) {
      response = {};
      return false;
    }
    response.token = logical_.token;
    return true;
  }

  void cancel() noexcept {
    pending_ = false;
  }

private:
  output::ShellyRpcRequest logical_{};
  std::uint64_t next_{};
  bool pending_{};
};

} // namespace growbox::app::climate_io::runtime
