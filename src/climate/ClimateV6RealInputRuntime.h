#pragma once

namespace growbox::app::climate_io {

#ifdef BLOOMML_LAB_NATIVE_COMMISSIONING
namespace runtime::admin {
struct NativeCommissioningMaterial;
}
[[noreturn]] void runClimateV6RealInputRuntime(
    const runtime::admin::NativeCommissioningMaterial* commissioning = nullptr) noexcept;
#else
[[noreturn]] void runClimateV6RealInputRuntime() noexcept;
#endif

} // namespace growbox::app::climate_io
