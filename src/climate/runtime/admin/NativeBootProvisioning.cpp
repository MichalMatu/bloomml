#include "climate/runtime/admin/NativeBootProvisioning.h"

#include "climate/runtime/admin/NativeBootClockReference.h"
#include "climate/runtime/admin/NativeCommissioningMaterial.h"
#include "climate/runtime/admin/NativePrivateIngress.h"

#include <cstdio>
#include <driver/uart.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <sdkconfig.h>

namespace growbox::app::climate_io::runtime::admin {
namespace {

constexpr auto kUart = static_cast<uart_port_t>(CONFIG_ESP_CONSOLE_UART_NUM);
NativePrivateIngress ingress;
NativeBootClockReference reference;
NativeCommissioningMaterial material;
std::array<char, 24U> origin{};

std::uint64_t nowMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}

void eraseScratch(std::array<char, 96U>& scratch) noexcept {
  auto* bytes = reinterpret_cast<volatile unsigned char*>(scratch.data());
  for (std::size_t i = 0; i < scratch.size(); ++i)
    bytes[i] = 0U;
}

[[noreturn]] void reject() noexcept {
  ingress.discard();
  std::printf("native bootstrap rejected; reset required\n");
  // No late private bytes enter the normal command parser.
  for (;;) {
    (void)uart_flush_input(kUart);
    vTaskDelay(pdMS_TO_TICKS(100U));
  }
}

bool enabled() noexcept {
  return true; // immutable, explicitly provisioned isolated boot only
}

bool readOnly(output::OutputEndpointId, SocketTransport) noexcept {
  return false; // first native session cannot reserve a relay command
}

bool entropy(LocalSessionToken& token) noexcept {
  // Called by authenticated TLS task only while station/radio is admitted.
  // LocalSessionOwner rechecks admission after generation.
  esp_fill_random(token.data(), token.size());
  return true;
}

bool clockReference(const CycleSnapshot& sample, std::uint64_t& utc) noexcept {
  return reference.atCapture(sample.captured_ms, utc);
}

} // namespace

const NativeCommissioningMaterial* receiveNativeBootMaterial() noexcept {
  std::size_t asset_count{};
  const auto* assets = bloomml_native_admin_assets(asset_count);
  if (!assets || !asset_count || asset_count > 32U)
    reject();
  if (!uart_is_driver_installed(kUart) &&
      uart_driver_install(kUart, 1024, 2048, 0, nullptr, 0) != ESP_OK)
    reject();
  if (uart_flush_input(kUart) != ESP_OK || !ingress.arm(nowMs()))
    reject();

  std::printf("native bootstrap ready; UTC8 + length2 + BLM1\n");
  std::fflush(stdout);
  std::array<char, 96U> scratch{};
  unsigned clock_bytes = 0U;
  while (ingress.state() == NativePrivateState::Receiving) {
    const int count = uart_read_bytes(kUart, scratch.data(), scratch.size(), pdMS_TO_TICKS(20U));
    const auto now = nowMs();
    ingress.tick(now);
    if (count < 0 || ingress.state() == NativePrivateState::Rejected) {
      eraseScratch(scratch);
      reject();
    }
    std::size_t offset = 0U;
    while (offset < static_cast<std::size_t>(count) && clock_bytes < 8U) {
      if (clock_bytes == 0U)
        reference.received_ms = now;
      reference.utc_s = reference.utc_s * 256U + static_cast<std::uint8_t>(scratch[offset++]);
      ++clock_bytes;
    }
    if (offset < static_cast<std::size_t>(count))
      (void)ingress.consume({scratch.data() + offset, static_cast<std::size_t>(count) - offset},
                            now);
    eraseScratch(scratch);
  }
  const auto* decoded = ingress.material();
  std::uint64_t check{};
  if (!decoded || !reference.atCapture(nowMs(), check) || uart_flush_input(kUart) != ESP_OK)
    reject();

  const auto& ip = decoded->origin_ip;
  const int length = std::snprintf(origin.data(), origin.size(), "https://%u.%u.%u.%u",
                                   static_cast<unsigned>(ip[0]), static_cast<unsigned>(ip[1]),
                                   static_cast<unsigned>(ip[2]), static_cast<unsigned>(ip[3]));
  if (length <= 0 || static_cast<std::size_t>(length) >= origin.size())
    reject();
  material.shelly = decoded->shelly;
  material.password = &decoded->password;
  material.entropy = entropy;
  material.identity = {reinterpret_cast<const std::uint8_t*>(decoded->certificate.data()),
                       decoded->certificate.size(),
                       reinterpret_cast<const std::uint8_t*>(decoded->private_key.data()),
                       decoded->private_key.size()};
  material.origin = {origin.data(), static_cast<std::size_t>(length)};
  material.assets = assets;
  material.asset_count = asset_count;
  material.enabled = enabled;
  material.endpoint_ready = readOnly;
  material.clock_reference = clockReference;
  std::printf("native bootstrap received; read-only; configure Wi-Fi via private console\n");
  return &material;
}

} // namespace growbox::app::climate_io::runtime::admin
