#pragma once

#include <cstddef>
#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

struct NativeAdminAsset {
  std::string_view target;
  const char* content_type{};
  const char* content_encoding{};
  const char* data{};
  std::size_t size{};
};

// Generated from a validated, bounded native admin package. No filesystem
// lookup or mutable asset storage on the device.
extern "C" const NativeAdminAsset* bloomml_native_admin_assets(std::size_t& count) noexcept;
extern "C" const char* bloomml_native_admin_source_sha256() noexcept;
extern "C" const char* bloomml_native_admin_package_sha256() noexcept;

} // namespace growbox::app::climate_io::runtime::admin
