#pragma once
#include "climate/output/ConfiguredOutputEquipment.h"
namespace growbox::app::climate_io::runtime::profile {
class RfPhysicalEnrollment final {
public:
  using Bindings = output::ConfiguredOutputEquipment::Bindings;
  bool bind(const Bindings& bindings, std::size_t count, bool radio_ready) noexcept {
    if (bound_ || !radio_ready || !count || count > bindings.size())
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
    return true;
  }
  // Trusted physical console only: caller confirms this known preset's
  // intended outlet is physically OFF. No claim of independent telemetry.
  bool confirmOff(std::uint32_t slot, std::uint64_t now) noexcept {
    if (!bound_)
      return false;
    for (std::size_t i = 0; i < count_; ++i)
      if (bindings_[i].locator == slot) {
        enrolled_[i] = confirmed_[i] = true;
        observed_[i] = now;
        return true;
      }
    return false;
  }
  bool enrolled(const output::OutputAdapterBinding& route) const noexcept {
    const auto i = find(route);
    return i < count_ && enrolled_[i];
  }
  bool offConfirmed(const output::OutputAdapterBinding& route, std::uint64_t now) const noexcept {
    const auto i = find(route);
    return i < count_ && enrolled_[i] && confirmed_[i] && now >= observed_[i] &&
           now - observed_[i] <= 120000U;
  }
  bool beforeSend(const output::OutputAdapterBinding& route) noexcept {
    const auto i = find(route);
    if (i >= count_ || !enrolled_[i])
      return false;
    // Invalidate before transmission, even if the driver later fails.
    confirmed_[i] = false;
    return true;
  }
  Bindings catalog(std::size_t& count) const noexcept {
    Bindings result{};
    count = 0;
    for (std::size_t i = 0; i < count_; ++i)
      if (enrolled_[i])
        result[count++] = bindings_[i];
    return result;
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
  std::array<bool, output::kOutputEndpointCapacity> enrolled_{}, confirmed_{};
  std::array<std::uint64_t, output::kOutputEndpointCapacity> observed_{};
  std::size_t count_{};
  bool bound_{};
};
} // namespace growbox::app::climate_io::runtime::profile
