#pragma once
#include "IpoShellyLocator.h"
#include "climate/runtime/network/ShellyReadOnlyHttp.h"
#include "climate/runtime/profile/IpoProfileWire.h"
#include <nvs.h>
namespace growbox::app::climate_io::runtime::profile {
class ShellyIdentityStore final {
public:
  using Wire = std::array<std::uint8_t, 4U + 12U * ShellyReadOnlyTargets::kCapacity + 4U>;
  enum class Result : std::uint8_t { Ok, Missing, Unavailable, Invalid, Indeterminate };
  static bool contains(const ShellyReadOnlyTargets& targets,
                       const ShellyReadOnlyLocation& location) noexcept {
    for (std::size_t i = 0; i < targets.count && i < targets.locations.size(); ++i)
      if (targets.locations[i].ipv4 == location.ipv4 &&
          output::sameShellyChannel(targets.locations[i].channel, location.channel))
        return true;
    return false;
  }
  static bool encode(const ShellyReadOnlyTargets& targets, Wire& wire) noexcept {
    wire = {};
    if (targets.count && !targets.valid())
      return false;
    wire[0] = 'S';
    wire[1] = 'I';
    wire[2] = 1U;
    wire[3] = static_cast<std::uint8_t>(targets.count);
    std::size_t pos = 4;
    for (std::size_t i = 0; i < targets.count; ++i) {
      const auto& item = targets.locations[i];
      // On disk an identity is ALWAYS a read-only observation target.
      if (item.channel.actuator)
        return false;
      for (auto x : item.ipv4)
        wire[pos++] = x;
      for (auto x : item.channel.mac)
        wire[pos++] = x;
      wire[pos++] = item.channel.generation;
      wire[pos++] = item.channel.component;
    }
    const auto crc = profileCrc32(wire.data(), wire.size() - 4U);
    for (std::size_t i = 0; i < 4; ++i)
      wire[wire.size() - 4U + i] = static_cast<std::uint8_t>(crc >> (8 * i));
    return true;
  }
  static bool decode(const Wire& wire, ShellyReadOnlyTargets& targets) noexcept {
    targets = {};
    if (wire[0] != 'S' || wire[1] != 'I' || wire[2] != 1U ||
        wire[3] > ShellyReadOnlyTargets::kCapacity)
      return false;
    std::uint32_t crc = 0;
    for (std::size_t i = 0; i < 4; ++i)
      crc |= std::uint32_t(wire[wire.size() - 4U + i]) << (8 * i);
    if (crc != profileCrc32(wire.data(), wire.size() - 4U))
      return false;
    ShellyReadOnlyTargets candidate{};
    candidate.count = wire[3];
    std::size_t pos = 4;
    for (std::size_t i = 0; i < candidate.count; ++i) {
      auto& item = candidate.locations[i];
      for (auto& x : item.ipv4)
        x = wire[pos++];
      for (auto& x : item.channel.mac)
        x = wire[pos++];
      item.channel.generation = wire[pos++];
      item.channel.component = wire[pos++];
      item.channel.actuator = false;
    }
    Wire canonical{};
    if (!encode(candidate, canonical) || canonical != wire)
      return false;
    targets = candidate;
    return true;
  }
  // Exact canonical profile bytes and selected identity pins. The existing
  // serialized runtime owner is the only caller. Scratch lives in its static
  // object (internal RAM for NVS), not nested control-stack frames.
  static constexpr std::size_t kSealHeaderBytes = 4U;
  static constexpr std::size_t kMaximumSealBytes =
      kSealHeaderBytes + kMaximumProfileWireBytes + Wire{}.size();

  bool profileMatches(const DurableIpoProfile& profile,
                      const ShellyReadOnlyTargets& catalog) const noexcept {
    Wire pins{};
    bool needed{};
    if (!projectPins(profile, catalog, pins, needed))
      return false;
    if (!needed)
      return true;
    return encodeIpoProfile(profile, encoded_) == IpoProfileCodecStatus::Ok &&
           durablePinsMatch(profile, pins) && readSeal(profile.generation, pins);
  }
  bool sealProfile(const DurableIpoProfile& profile,
                   const ShellyReadOnlyTargets& catalog) const noexcept {
    Wire pins{};
    bool needed{};
    if (!projectPins(profile, catalog, pins, needed))
      return false;
    if (!needed)
      return true;
    if (encodeIpoProfile(profile, encoded_) != IpoProfileCodecStatus::Ok ||
        !durablePinsMatch(profile, pins))
      return false;
    if (readSeal(profile.generation, pins))
      return true;
    // Write only the actual encoded length, not a padded maximum-size blob.
    seal_buffer_[0] = 'P';
    seal_buffer_[1] = 'S';
    seal_buffer_[2] = static_cast<std::uint8_t>(encoded_.size);
    seal_buffer_[3] = static_cast<std::uint8_t>(encoded_.size >> 8U);
    std::memcpy(seal_buffer_.data() + kSealHeaderBytes, encoded_.bytes.data(), encoded_.size);
    std::memcpy(seal_buffer_.data() + kSealHeaderBytes + encoded_.size, pins.data(), pins.size());
    nvs_handle_t handle{};
    if (nvs_open("gb_ipoident", NVS_READWRITE, &handle) != ESP_OK)
      return false;
    const auto written =
        nvs_set_blob(handle, sealKey(profile.generation), seal_buffer_.data(), sealSize());
    if (written == ESP_OK)
      (void)nvs_commit(handle);
    nvs_close(handle);
    return readSeal(profile.generation, pins);
  }

  Result load(ShellyReadOnlyTargets& targets) const noexcept {
    targets = {};
    nvs_handle_t handle{};
    const auto opened = nvs_open("gb_ipoident", NVS_READONLY, &handle);
    if (opened == ESP_ERR_NVS_NOT_FOUND)
      return Result::Missing;
    if (opened != ESP_OK)
      return Result::Unavailable;
    Wire wire{};
    std::size_t size = wire.size();
    const auto read = nvs_get_blob(handle, "shelly_v1", wire.data(), &size);
    nvs_close(handle);
    if (read == ESP_ERR_NVS_NOT_FOUND)
      return Result::Missing;
    if (read != ESP_OK)
      return Result::Unavailable;
    return size == wire.size() && decode(wire, targets) ? Result::Ok : Result::Invalid;
  }
  Result save(const ShellyReadOnlyTargets& targets) const noexcept {
    Wire expected{};
    if (!encode(targets, expected))
      return Result::Invalid;
    ShellyReadOnlyTargets previous{};
    const auto before = load(previous);
    Wire prior{};
    if (before == Result::Ok && encode(previous, prior) && prior == expected)
      return Result::Ok;
    if (before != Result::Ok && before != Result::Missing)
      return before;
    nvs_handle_t handle{};
    if (nvs_open("gb_ipoident", NVS_READWRITE, &handle) != ESP_OK)
      return Result::Unavailable;
    auto written = nvs_set_blob(handle, "shelly_v1", expected.data(), expected.size());
    if (written == ESP_OK)
      written = nvs_commit(handle);
    nvs_close(handle);
    // Treat actual exact readback as authoritative after ambiguous commit.
    // Unknown/corrupt state never authorizes an actuator.
    ShellyReadOnlyTargets actual{};
    Wire observed{};
    const auto after = load(actual);
    if (after == Result::Ok && encode(actual, observed) && observed == expected)
      return Result::Ok;
    if ((before == Result::Missing && after == Result::Missing) ||
        (before == Result::Ok && after == Result::Ok && observed == prior))
      return Result::Unavailable;
    return Result::Indeterminate;
  }

private:
  static bool projectPins(const DurableIpoProfile& profile, const ShellyReadOnlyTargets& catalog,
                          Wire& pins, bool& needed) noexcept {
    pins = {};
    needed = false;
    if (profile.kind != IpoStoredProfileKind::NeutralDraft ||
        validateIpoStoredRecord(profile) != IpoProfileCodecStatus::Ok)
      return false;
    const auto plan = ::growbox::ipo::buildOutputPlan(
        static_cast<const ::growbox::ipo::Inventory&>(profile.graph));
    if (!plan.valid())
      return false;
    ShellyReadOnlyTargets selected{};
    for (std::size_t i = 0; i < plan.count; ++i) {
      const auto& entry = plan.entries[i];
      if (entry.driver != ::growbox::ipo::Driver::ShellySwitchMeter)
        continue;
      needed = true;
      ::growbox::ipo::ShellyLocator locator{};
      if (!catalog.valid() ||
          !::growbox::ipo::decodeShellyLocator(entry.physical_locator, locator) ||
          selected.count >= selected.locations.size())
        return false;
      const ShellyReadOnlyLocation* found = nullptr;
      for (std::size_t j = 0; j < catalog.count; ++j) {
        const auto& item = catalog.locations[j];
        if (item.ipv4 == locator.ipv4 && item.channel.component == locator.component) {
          if (found)
            return false;
          found = &item;
        }
      }
      if (!found)
        return false;
      selected.locations[selected.count] = *found;
      selected.locations[selected.count++].channel.actuator = false;
    }
    return !needed || encode(selected, pins);
  }
  static const char* sealKey(std::uint32_t generation) noexcept {
    return generation % 2U ? "profile_odd" : "profile_even";
  }
  std::size_t sealSize() const noexcept {
    return kSealHeaderBytes + encoded_.size + Wire{}.size();
  }
  bool readSeal(std::uint32_t generation, const Wire& pins) const noexcept {
    nvs_handle_t handle{};
    if (nvs_open("gb_ipoident", NVS_READONLY, &handle) != ESP_OK)
      return false;
    std::size_t size = seal_buffer_.size();
    const auto status = nvs_get_blob(handle, sealKey(generation), seal_buffer_.data(), &size);
    nvs_close(handle);
    return status == ESP_OK && size == sealSize() && seal_buffer_[0] == 'P' &&
           seal_buffer_[1] == 'S' && seal_buffer_[2] == static_cast<std::uint8_t>(encoded_.size) &&
           seal_buffer_[3] == static_cast<std::uint8_t>(encoded_.size >> 8U) &&
           std::memcmp(seal_buffer_.data() + kSealHeaderBytes, encoded_.bytes.data(),
                       encoded_.size) == 0 &&
           std::memcmp(seal_buffer_.data() + kSealHeaderBytes + encoded_.size, pins.data(),
                       pins.size()) == 0;
  }
  bool durablePinsMatch(const DurableIpoProfile& profile, const Wire& expected) const noexcept {
    ShellyReadOnlyTargets durable{};
    Wire actual{};
    bool needed{};
    return load(durable) == Result::Ok && projectPins(profile, durable, actual, needed) && needed &&
           actual == expected;
  }
  mutable EncodedIpoProfile encoded_{};
  mutable std::array<std::uint8_t, kMaximumSealBytes> seal_buffer_{};
};
} // namespace growbox::app::climate_io::runtime::profile
