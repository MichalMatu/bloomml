#pragma once
#include "climate/output/ConfiguredOutputEquipment.h"
namespace growbox::app::climate_io::runtime::profile {
class RfOutputCatalog final {
public:
  using Bindings = output::ConfiguredOutputEquipment::Bindings;
  bool bind(const Bindings& bindings, std::size_t count, bool radio_ready) noexcept {
    if (bound_ || !count || count > bindings.size())
      return false;
    for (std::size_t i = 0; i < count; ++i) {
      const auto& a = bindings[i];
      if (a.driver != ::growbox::ipo::Driver::Rf433BinarySocket || !a.locator || !a.adapter ||
          !output::isValidOutputEndpoint(a.endpoint) ||
          !output::isValidOutputEndpoint(a.adapter_endpoint))
        return false;
      for (std::size_t j = 0; j < i; ++j) {
        const auto& b = bindings[j];
        if (a.locator == b.locator || a.endpoint == b.endpoint ||
            (a.adapter == b.adapter && a.adapter_endpoint == b.adapter_endpoint))
          return false;
      }
    }
    bindings_ = bindings;
    count_ = count;
    bound_ = true;
    radio_ready_ = radio_ready;
    return true;
  }
  bool ready(const output::OutputAdapterBinding& route) const noexcept {
    return radio_ready_ && registered(route);
  }
  const Bindings& registeredCatalog(std::size_t& count) const noexcept {
    count = count_;
    return bindings_;
  }
  bool registered(const output::OutputAdapterBinding& route) const noexcept {
    return find(route) < count_;
  }
  const output::OutputAdapterBinding* byLocator(std::uint32_t slot) const noexcept {
    for (std::size_t i = 0; i < count_; ++i)
      if (bindings_[i].locator == slot)
        return &bindings_[i];
    return nullptr;
  }

private:
  std::size_t find(const output::OutputAdapterBinding& route) const noexcept {
    for (std::size_t i = 0; i < count_; ++i) {
      const auto& a = bindings_[i];
      if (a.driver == route.driver && a.locator == route.locator && a.endpoint == route.endpoint &&
          a.adapter_endpoint == route.adapter_endpoint && a.adapter == route.adapter)
        return i;
    }
    return count_;
  }
  Bindings bindings_{};
  std::size_t count_{};
  bool bound_{};
  bool radio_ready_{};
};
} // namespace growbox::app::climate_io::runtime::profile
