#include "climate/runtime/console/Stage28ServiceConsole.h"

#include "climate/runtime/console/Stage28ServiceConsoleRouter.h"
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
#include "climate/runtime/network/LocalShellyDiagnostic.h"
#include "climate/runtime/network/LocalShellyObservationRequest.h"
#endif
#if defined(BLOOMML_LOCAL_HTTP) && defined(BLOOMML_WIFI_PROVISIONING)
#include "climate/runtime/network/LocalWifiConfigRequest.h"
#endif
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/runtime/admin/EspLocalHttpPanel.h"
#endif

#include <array>
#include <cstring>
#include <driver/uart.h>
#include <sdkconfig.h>
#include <string_view>

namespace growbox::app::climate_io::runtime {
namespace {
#if !defined(CONFIG_ESP_CONSOLE_UART_NUM)
#error "Stage28 service console requires an ESP-IDF UART primary console"
#endif
constexpr uart_port_t kServiceConsoleUart = static_cast<uart_port_t>(CONFIG_ESP_CONSOLE_UART_NUM);
constexpr int kServiceConsoleRxBufferBytes = 1024;
constexpr int kServiceConsoleTxBufferBytes = 2048;
} // namespace

Stage28ServiceConsole::Stage28ServiceConsole(Config config, native::BleClimateScanner& ble,
                                             native::Scd41InsideSource& scd41,
                                             native::Ds3231ClockSource& clock,
                                             RfDiagnostics& rf_diagnostics) noexcept
    : enabled_(config.enabled), real_outputs_active_(config.real_outputs_active),
      output_commands_({config.real_outputs_active, config.automation_control,
                        config.manual_control, config.maintenance_control},
                       *this),
      storage_commands_(config.storage_logger, *this),
      system_commands_({config.firmware_sha, config.real_outputs_active, config.timing_metrics,
                        config.schedule_profile, config.profile_store, config.inside_source,
                        config.nearby_source, config.profile_activation},
                       ble, scd41, clock, rf_diagnostics, *this, output_commands_) {
#ifdef BLOOMML_WIFI_PROVISIONING
  wifi_provisioning_ = config.wifi_provisioning;
#endif
}

bool Stage28ServiceConsole::realOutputsActive() const noexcept {
  return real_outputs_active_ != nullptr && *real_outputs_active_;
}
const char* Stage28ServiceConsole::outputModeName() const noexcept {
  return realOutputsActive() ? "real-bounded" : "fake-locked";
}

bool Stage28ServiceConsole::begin() noexcept {
  if (!enabled_) {
    return false;
  }

  if (!uart_is_driver_installed(kServiceConsoleUart)) {
    const esp_err_t install_result =
        uart_driver_install(kServiceConsoleUart, kServiceConsoleRxBufferBytes,
                            kServiceConsoleTxBufferBytes, 0, nullptr, 0);
    if (install_result != ESP_OK) {
      return false;
    }
  }
  if (uart_flush_input(kServiceConsoleUart) != ESP_OK) {
    return false;
  }

  ready_ = true;
  writeText("\r\n=== Growbox service console ===\r\n");
  writeFormatted("Automatic output mode: %s.\r\n", outputModeName());
  printHelp();
  printPrompt();
  return true;
}

void Stage28ServiceConsole::poll(std::uint64_t now_ms) noexcept {
  if (!ready_) {
    return;
  }

#ifdef BLOOMML_WIFI_PROVISIONING
  wifi_ingress_.tick(now_ms);
  const auto wipeBytes = [](auto& bytes) {
    auto* data = reinterpret_cast<volatile unsigned char*>(bytes.data());
    for (std::size_t i = 0; i < bytes.size(); ++i)
      data[i] = 0U;
  };
#endif
  std::array<std::uint8_t, 96U> buffer{};
  const int received = uart_read_bytes(kServiceConsoleUart, buffer.data(), buffer.size(), 0U);
  if (received <= 0) {
    return;
  }

#ifdef BLOOMML_WIFI_PROVISIONING
  if (wifi_ingress_.ownsInput()) {
    RuntimeWifiConfig config{};
    for (int index = 0; index < received; ++index) {
      const auto result = wifi_ingress_.consume(static_cast<char>(buffer[index]), now_ms, config);
      if (result == PrivateIngressResult::Ready || result == PrivateIngressResult::Rejected) {
        const bool queued = result == PrivateIngressResult::Ready && wifi_provisioning_ &&
                            wifi_provisioning_->submit(config);
        clearRuntimeWifiConfig(config);
        wipeBytes(buffer);
        // Drop trailing bytes from this batch and queued UART input.
        (void)uart_flush_input(kServiceConsoleUart);
        writeText(queued ? "wifi provisioning queued\r\n" : "wifi provisioning rejected\r\n");
        printPrompt();
        return;
      }
    }
    clearRuntimeWifiConfig(config);
    wipeBytes(buffer);
    return;
  }
#endif
  for (int index = 0; index < received; ++index) {
    const char character = static_cast<char>(buffer[index]);
    if (character == '\r') {
      continue;
    }
    if (character == '\b' || character == 0x7F) {
      if (!discarding_ && length_ > 0U) {
        --length_;
#ifndef BLOOMML_WIFI_PROVISIONING
        writeText("\b \b");
#endif
      }
      continue;
    }
    if (character == '\n') {
      writeText("\r\n");
      if (discarding_) {
        writeText("error: command line too long\r\n");
      } else if (length_ > 0U) {
        line_[length_] = '\0';
        processLine(now_ms);
      }
      length_ = 0U;
      discarding_ = false;
#ifdef BLOOMML_WIFI_PROVISIONING
      wipeBytes(line_);
      if (wifi_ingress_.ownsInput()) {
        wipeBytes(buffer);
        (void)uart_flush_input(kServiceConsoleUart);
        writeText("wifi private input ready; send one frame followed by LF\r\n");
        return;
      }
#endif
      printPrompt();
      continue;
    }
    if (discarding_) {
      continue;
    }
    if (length_ >= kMaximumLineBytes) {
      discarding_ = true;
      length_ = 0U;
      continue;
    }
    if (character >= 0x20 && character <= 0x7E) {
      line_[length_++] = character;
#ifndef BLOOMML_WIFI_PROVISIONING
      char echo[2]{character, '\0'};
      writeText(echo);
#endif
    }
  }
#ifdef BLOOMML_WIFI_PROVISIONING
  wipeBytes(buffer);
#endif
}

void Stage28ServiceConsole::processLine(std::uint64_t now_ms) noexcept {
  const std::string_view rf_confirmation(line_.data(), length_);
  constexpr std::string_view rf_prefix = "rf confirm-off ";
  if (rf_confirmation.substr(0, rf_prefix.size()) == rf_prefix) {
    const auto args = rf_confirmation.substr(rf_prefix.size());
    const bool accepted = args.size() == 1U && args[0] >= '1' && args[0] <= '3' &&
                          rf_off_confirmation_ &&
                          rf_off_confirmation_(rf_confirmation_context_,
                                               static_cast<std::uint32_t>(args[0] - '0'), now_ms);
    writeText(accepted ? "rf physical off attestation accepted; no transmission\r\n"
                       : "rf physical off attestation rejected\r\n");
    return;
  }
#ifdef BLOOMML_LOCAL_HTTP
  const std::string_view owner_line(line_.data(), length_);
  if (owner_line == "owner proof revoke") {
    if (owner_proof_panel_)
      owner_proof_panel_->revokeOwnerProof();
    writeText("owner_proof revoked\r\n");
    return;
  }
  if (owner_line == "owner proof issue") {
    admin::LocalSessionToken secret{};
    admin::SessionAdmission admission{};
    std::uint64_t now{};
    // Only the existing local physical service console can issue a key.
    // Physical enrollment is independent of normal output mode.
    const bool issued = owner_proof_panel_ && real_outputs_active_ &&
                        owner_proof_panel_->issueOwnerProof(secret, admission, now);
    if (issued) {
      writeFormatted("owner_proof service=%llu epoch=%llu now_ms=%llu expires_ms=%llu key=",
                     static_cast<unsigned long long>(admission.service),
                     static_cast<unsigned long long>(admission.epoch),
                     static_cast<unsigned long long>(now),
                     static_cast<unsigned long long>(admission.expires_ms));
      constexpr char hex[] = "0123456789abcdef";
      char text[65]{};
      for (std::size_t i = 0U; i < secret.size(); ++i) {
        text[2U * i] = hex[secret[i] >> 4U];
        text[2U * i + 1U] = hex[secret[i] & 15U];
      }
      writeText(text);
      volatile char* clear = text;
      for (std::size_t i = 0U; i < sizeof(text); ++i)
        clear[i] = 0;
      owner_proof_panel_->clearOwnerProof(secret);
      writeText("\r\n");
    } else {
      writeText("owner_proof unavailable\r\n");
    }
    return;
  }
#endif
#ifdef BLOOMML_LOCAL_SHELLY_DIAGNOSTIC
  const std::string_view observation(line_.data(), length_);
  if (observation.substr(0U, 14U) == "shelly enroll ") {
    ShellyReadOnlyTargets targets{};
    const bool accepted =
        shelly_enrollment_ &&
        decodeLocalShellyObservationRequest(observation, targets, "shelly enroll ") &&
        shelly_enrollment_(shelly_enrollment_context_, targets, now_ms);
    writeText(accepted ? "shelly identity enrollment saved; no transmission\r\n"
                       : "shelly identity enrollment rejected\r\n");
    return;
  }
  if (observation.substr(0U, 15U) == "shelly observe ") {
    ShellyReadOnlyTargets targets{};
    const bool accepted = local_shelly_ && real_outputs_active_ && !realOutputsActive() &&
                          decodeLocalShellyObservationRequest(observation, targets) &&
                          local_shelly_->requestTargets(targets);
    writeFormatted("shelly_observe queued=%d read_only=1 count=%u\r\n", accepted,
                   accepted ? static_cast<unsigned>(targets.count) : 0U);
    return;
  }
#endif
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  const std::string_view line(line_.data(), length_);
  if (line == "http rf revoke") {
    if (local_rf_panel_)
      local_rf_panel_->revokeRfCommand();
    writeText("http_rf revoked\r\n");
    return;
  }
  constexpr std::string_view prefix = "http rf ";
  if (line.substr(0, prefix.size()) == prefix) {
    const auto args = line.substr(prefix.size());
    const bool valid = args.size() >= 4U && args[0] >= '1' && args[0] <= '3' && args[1] == ' ' &&
                       (args.substr(2) == "on" || args.substr(2) == "off");
    const bool accepted =
        valid && local_rf_panel_ &&
        local_rf_panel_->armRfCommand(static_cast<output::OutputEndpointId>(args[0] - '0'),
                                      args.substr(2) == "on" ? output::BinaryOutputState::On
                                                             : output::BinaryOutputState::Off);
    writeFormatted("http_rf armed=%d lifetime_ms=15000 exact_command_only=1\r\n", accepted);
    return;
  }
#endif
#ifdef BLOOMML_WIFI_PROVISIONING
#ifdef BLOOMML_LOCAL_HTTP
  // The already available physical UART is the service interface; never
  // expose this command through HTTP. The Wi-Fi owner retains AP readiness,
  // pending-operation admission, durable save and RTC sample sequencing.
  if (std::strcmp(line_.data(), "wifi internet_time status") == 0) {
    if (wifi_provisioning_ && real_outputs_active_ && !realOutputsActive())
      writeFormatted("internet_time enabled=%d operation=%s\r\n",
                     wifi_provisioning_->internetTimeEnabled(), wifi_provisioning_->localResult());
    else
      writeText("internet_time unavailable\r\n");
    return;
  }
  bool requested_time = false;
  if (decodeServiceInternetTimeRequest(std::string_view(line_.data(), length_),
                                       real_outputs_active_, requested_time)) {
    const bool accepted =
        wifi_provisioning_ && wifi_provisioning_->submitInternetTime(requested_time);
    writeText(accepted ? "internet_time queued\r\n" : "internet_time rejected\r\n");
    return;
  }
#endif
  if (std::strcmp(line_.data(), "wifi status") == 0) {
    writeFormatted("wifi state=%s ready=%d\r\n",
                   wifi_provisioning_ ? wifi_provisioning_->status() : "unavailable",
                   wifi_provisioning_ && wifi_provisioning_->ready());
    return;
  }
  if (std::strcmp(line_.data(), "wifi provision") == 0) {
#ifdef BLOOMML_LOCAL_HTTP
    writeText("wifi provisioning unavailable; use local setup AP\r\n");
#else
    if (!wifi_provisioning_ || realOutputsActive() || !wifi_ingress_.arm(now_ms))
      writeText("wifi provisioning unavailable\r\n");
#endif
    return;
  }
#endif
  const ServiceConsoleCommand command = parseServiceConsoleCommand(line_.data());
  const ServiceConsoleCommandDomain domain = serviceConsoleCommandDomain(command.kind);
  switch (domain) {
  case ServiceConsoleCommandDomain::None:
    return;
  case ServiceConsoleCommandDomain::Builtin:
    if (command.kind == ServiceConsoleCommandKind::Help) {
      printHelp();
      return;
    }
    break;
  case ServiceConsoleCommandDomain::Output:
    if (output_commands_.handle(command, now_ms)) {
      return;
    }
    break;
  case ServiceConsoleCommandDomain::Storage:
    if (storage_commands_.handle(command)) {
      return;
    }
    break;
  case ServiceConsoleCommandDomain::System:
    if (system_commands_.handle(command, now_ms)) {
      return;
    }
    break;
  case ServiceConsoleCommandDomain::Invalid:
    break;
  }
  writeText("error: unknown/invalid command; type 'help'\r\n");
}

void Stage28ServiceConsole::printHelp() noexcept {
  writeText("\r\nCommands:\r\n");
  writeText("  0 | help | ?                     show this menu\r\n");
  writeText("  1 | status                       firmware/runtime/heap/RF status\r\n");
  writeText("  2 | sensors                      SCD41, TP357, Xiaomi and RTC snapshot\r\n");
  writeText("  3 | rf | rf list                 list known RF433 devices/codes\r\n");
  writeText("  automation [status]              show automation lifecycle state\r\n");
  writeText("  automation on|off                request high-level automation mode\r\n");
  writeText("  maintenance [status]             show maintenance lock state\r\n");
  writeText("  maintenance enter|exit           safe enter / explicit re-arm exit\r\n");
#if defined(BLOOMML_LOCAL_HTTP) && defined(BLOOMML_WIFI_PROVISIONING)
  writeText("  wifi internet_time status|on|off  physical service, locked outputs only\r\n");
#endif
  writeText("  rtc set-unix <epoch>             set DS3231 from UTC Unix seconds\r\n");
  writeText("  output lamp on|off               supervised manual lamp command\r\n");
  writeText("  output fan on|off                supervised manual fan command\r\n");
  writeText("  output humidifier on|off         supervised manual humidifier command\r\n");
  writeText(
      "  output <device> hold on|off      held supervisor intent; real admission required\r\n");
  writeText("  output <device> auto|status      release hold / report owner intent\r\n");
  writeText("  rf <device> on|off               compatibility alias for output command\r\n");
  writeText("  rf raw <device> on|off           maintenance-only raw RF diagnostic TX\r\n");
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  writeText("  http rf <1|2|3> on|off           arm one exact lab HTTP command for 15 s\r\n");
  writeText("  http rf revoke                   revoke lab HTTP command admission\r\n");
#endif
  writeText("  socket status                    maintenance and identification status\r\n");
  writeText("  socket set <device> on|off       maintenance-only socket command\r\n");
  writeText("  socket identify <device>         4 ON/OFF cycles, unloaded sockets only\r\n");
  writeText("  rf rx [50..5000]                 capture/decode one RF frame\r\n");
  writeText("  sdlog status                     SD logger status/counters\r\n");
  writeText("  sdlog list                       list GBLOG/*.JL with sizes\r\n");
  writeText("  sdlog read <file.JL> <off> <n>  read 1..384 bytes as Base64 + CRC32\r\n");
  writeText("  sdlog selftest                   durable write/read/delete SD probe\r\n");
  writeText("RTC stores UTC; lighting schedule converts UTC to Europe/Warsaw.\r\n");
  writeText("Configured manual outputs are supervisor-owned and mode/safety constrained.\r\n");
  writeText("Manual output completion is command truth, not physical load acknowledgement.\r\n");
  writeText("Raw RF TX requires MaintenanceLocked and is vetoed by conflicting hard safety.\r\n");
}

void Stage28ServiceConsole::writeText(const char* text) noexcept {
  if (!ready_ || text == nullptr) {
    return;
  }
  const std::size_t length = std::strlen(text);
  std::size_t offset = 0U;
  while (offset < length) {
    const int written = uart_write_bytes(kServiceConsoleUart, text + offset, length - offset);
    if (written <= 0) {
      break;
    }
    offset += static_cast<std::size_t>(written);
  }
}

void Stage28ServiceConsole::printPrompt() noexcept {
  writeText("growbox> ");
}

} // namespace growbox::app::climate_io::runtime
