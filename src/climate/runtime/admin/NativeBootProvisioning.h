#pragma once

namespace growbox::app::climate_io::runtime::admin {
struct NativeCommissioningMaterial;

// Isolated, asset-equipped lab boot only. An unsuccessful private frame
// remains in a locked boot hold until physical reset; no console fallback.
const NativeCommissioningMaterial* receiveNativeBootMaterial() noexcept;

} // namespace growbox::app::climate_io::runtime::admin
