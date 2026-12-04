#pragma once

#include "climate/output/OutputExecution.h"

namespace growbox::app::output {

class OutputTransport {
public:
  virtual ~OutputTransport() = default;
  // Explicit opt-in for isolated unassigned physical endpoint commissioning.
  virtual bool admitsCommissioning(OutputEndpointId) const noexcept {
    return false;
  }
  virtual TxResult send(const OutputCommand& command) noexcept = 0;
};

} // namespace growbox::app::output
