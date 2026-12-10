#include "climate/runtime/console/Stage28ServiceConsoleSystemCommands.h"

#include "climate/input/ble/BleClimateScanner.h"
#include "climate/input/rtc/Ds3231ClockSource.h"
#include "climate/input/sensors/Scd41InsideSource.h"
#include "climate/rf433/Rf433HardwareConfig.h"
#include "climate/runtime/RuntimeAdapters.h"
#include "climate/runtime/diagnostics/RfDiagnostics.h"
#include "climate/runtime/schedule/EuropeWarsawTime.h"

#include <array>

namespace growbox::app::climate_io::runtime {
namespace {
struct KnownRfDevice {
  ServiceConsoleRfDevice id;
  const char* physical_name;
  const rf433::RemoteSocketHardwareConfig* hardware;
  const char* tx_status;
};
constexpr std::array<KnownRfDevice, 3U> kKnownRfDevices{{
    {ServiceConsoleRfDevice::Lamp, "lamp", &rf433::kRemoteSocket2,
     "physically validated; Shelly signature about +97W"},
    {ServiceConsoleRfDevice::Fan, "fan", &rf433::kRemoteSocket1,
     "physically validated; Shelly signature about +2.9W"},
    {ServiceConsoleRfDevice::Humidifier, "humidifier", &rf433::kRemoteSocket3,
     "physically validated; Shelly signature about +15.7W"},
}};

} // namespace

bool Stage28ServiceConsoleSystemCommands::realOutputsActive() const noexcept {
  return config_.real_outputs_active != nullptr && *config_.real_outputs_active;
}
const char* Stage28ServiceConsoleSystemCommands::outputModeName() const noexcept {
  return realOutputsActive() ? "real-bounded" : "fake-locked";
}

bool Stage28ServiceConsoleSystemCommands::handle(const ServiceConsoleCommand& command,
                                                 std::uint64_t now_ms) noexcept {
  switch (command.kind) {
  case ServiceConsoleCommandKind::Status:
    printStatus(now_ms);
    return true;
  case ServiceConsoleCommandKind::Sensors:
    printSensors(now_ms);
    return true;
  case ServiceConsoleCommandKind::RfList:
    printRfList();
    return true;
  case ServiceConsoleCommandKind::RfReceive:
    handleRfReceive(command);
    return true;
  case ServiceConsoleCommandKind::RtcSetUnix:
    handleRtcSetUnix(command, now_ms);
    return true;
  default:
    return false;
  }
}

void Stage28ServiceConsoleSystemCommands::printSensors(std::uint64_t now_ms) noexcept {
  InsideEnvironmentSnapshot scd{};
  const bool scd_sampled = scd41_.cachedSample(now_ms, scd);
  native::BleClimateReading tp357{};
  const bool tp357_sampled = ble_.sampleTp357(now_ms, tp357);
  native::BleClimateReading xiaomi{};
  const bool xiaomi_sampled = ble_.sampleXiaomi(now_ms, xiaomi);
  ClimateWallClockSnapshot rtc{};
  const bool rtc_sampled = clock_.sample(now_ms, rtc);

  sink_.writeText("sensors:\r\n");
  if (scd_sampled) {
    sink_.writeFormatted("  scd41 temp_c=%.2f rh_pct=%.2f co2_ppm=%.0f age_ms=%llu available=%d "
                         "reads=%lu errors=%lu invalid=%lu\r\n",
                         static_cast<double>(scd.air_temperature_c.value),
                         static_cast<double>(scd.relative_humidity_pct.value),
                         static_cast<double>(scd.co2_ppm.value),
                         static_cast<unsigned long long>(scd.air_temperature_c.age_ms),
                         scd41_.available(),
                         static_cast<unsigned long>(scd41_.successfulMeasurementCount()),
                         static_cast<unsigned long>(scd41_.readErrorCount()),
                         static_cast<unsigned long>(scd41_.invalidMeasurementCount()));
  } else {
    sink_.writeFormatted("  scd41 valid=0 available=%d reads=%lu errors=%lu invalid=%lu\r\n",
                         scd41_.available(),
                         static_cast<unsigned long>(scd41_.successfulMeasurementCount()),
                         static_cast<unsigned long>(scd41_.readErrorCount()),
                         static_cast<unsigned long>(scd41_.invalidMeasurementCount()));
  }

  if (tp357_sampled) {
    sink_.writeFormatted(
        "  tp357 temp_c=%.2f rh_pct=%.2f age_ms=%llu battery_pct=%u battery_valid=%d "
        "packets=%lu accepted=%lu rejected=%lu\r\n",
        static_cast<double>(tp357.temperature_c), static_cast<double>(tp357.relative_humidity_pct),
        static_cast<unsigned long long>(tp357.age_ms), tp357.battery_pct, tp357.has_battery,
        static_cast<unsigned long>(ble_.tp357PacketCount()),
        static_cast<unsigned long>(ble_.tp357AcceptedCount()),
        static_cast<unsigned long>(ble_.tp357RejectedCount()));
  } else {
    sink_.writeFormatted("  tp357 valid=0 packets=%lu accepted=%lu rejected=%lu\r\n",
                         static_cast<unsigned long>(ble_.tp357PacketCount()),
                         static_cast<unsigned long>(ble_.tp357AcceptedCount()),
                         static_cast<unsigned long>(ble_.tp357RejectedCount()));
  }

  if (xiaomi_sampled) {
    sink_.writeFormatted(
        "  xiaomi temp_c=%.2f rh_pct=%.2f age_ms=%llu battery_pct=%u battery_valid=%d "
        "packets=%lu accepted=%lu rejected=%lu\r\n",
        static_cast<double>(xiaomi.temperature_c),
        static_cast<double>(xiaomi.relative_humidity_pct),
        static_cast<unsigned long long>(xiaomi.age_ms), xiaomi.battery_pct, xiaomi.has_battery,
        static_cast<unsigned long>(ble_.xiaomiPacketCount()),
        static_cast<unsigned long>(ble_.xiaomiAcceptedCount()),
        static_cast<unsigned long>(ble_.xiaomiRejectedCount()));
  } else {
    sink_.writeFormatted("  xiaomi valid=0 packets=%lu accepted=%lu rejected=%lu\r\n",
                         static_cast<unsigned long>(ble_.xiaomiPacketCount()),
                         static_cast<unsigned long>(ble_.xiaomiAcceptedCount()),
                         static_cast<unsigned long>(ble_.xiaomiRejectedCount()));
  }

  EuropeWarsawLocalTime local{};
  const bool local_valid = rtc.valid && resolveEuropeWarsawLocalTime(rtc.unix_time_s, local);
  sink_.writeFormatted(
      "  rtc sampled=%d available=%d trusted=%d unix_time_s=%llu reads=%lu errors=%lu "
      "writes=%lu write_errors=%lu untrusted=%lu local_valid=%d",
      rtc_sampled, clock_.available(), rtc.valid && clock_.trusted(),
      static_cast<unsigned long long>(rtc.unix_time_s),
      static_cast<unsigned long>(clock_.successfulReadCount()),
      static_cast<unsigned long>(clock_.readErrorCount()),
      static_cast<unsigned long>(clock_.successfulWriteCount()),
      static_cast<unsigned long>(clock_.writeErrorCount()),
      static_cast<unsigned long>(clock_.untrustedReadCount()), local_valid);
  if (local_valid) {
    sink_.writeFormatted(" local=%04u-%02u-%02uT%02u:%02u:%02u offset_s=%ld dst=%d",
                         static_cast<unsigned>(local.year), static_cast<unsigned>(local.month),
                         static_cast<unsigned>(local.day), static_cast<unsigned>(local.hour),
                         static_cast<unsigned>(local.minute), static_cast<unsigned>(local.second),
                         static_cast<long>(local.utc_offset_seconds), local.daylight_saving);
  }
  sink_.writeText("\r\n");
}

void Stage28ServiceConsoleSystemCommands::printRfList() noexcept {
  sink_.writeFormatted("rf transport_ready=%d automatic_outputs=%s\r\n", rf_diagnostics_.ready(),
                       outputModeName());
  for (const KnownRfDevice& device : kKnownRfDevices) {
    sink_.writeFormatted("  %s label=%s on=%lu/0x%08lX off=%lu/0x%08lX bits=%u protocol=%u "
                         "pulse_us=%u repeat=%u status=%s\r\n",
                         device.physical_name, device.hardware->label,
                         static_cast<unsigned long>(device.hardware->on.key.code),
                         static_cast<unsigned long>(device.hardware->on.key.code),
                         static_cast<unsigned long>(device.hardware->off.key.code),
                         static_cast<unsigned long>(device.hardware->off.key.code),
                         device.hardware->on.key.bit_length, device.hardware->on.key.protocol,
                         device.hardware->on.pulse_us, device.hardware->on.repeat,
                         device.tx_status);
  }
}

void Stage28ServiceConsoleSystemCommands::handleRfReceive(
    const ServiceConsoleCommand& command) noexcept {
  if (!rf_diagnostics_.ready()) {
    sink_.writeText("error: RF transport is not ready; enable GROWBOX_RF433_LOOPBACK_ENABLED\r\n");
    return;
  }
  rf433::ReceiveEvidence evidence{};
  const bool captured = rf_diagnostics_.manualReceive(command.timeout_ms, evidence);
  if (!captured) {
    sink_.writeFormatted("rf_rx captured=0 timeout_ms=%lu\r\n",
                         static_cast<unsigned long>(command.timeout_ms));
    return;
  }
  sink_.writeFormatted("rf_rx captured=%d timeout_ms=%lu symbols=%u overflow=%d decode_status=%u "
                       "code=%lu bits=%u protocol=%u estimated_pulse_us=%u observed_repeats=%u\r\n",
                       evidence.rx_captured, static_cast<unsigned long>(command.timeout_ms),
                       static_cast<unsigned>(evidence.symbol_count), evidence.overflow,
                       static_cast<unsigned>(evidence.decoded.status),
                       static_cast<unsigned long>(evidence.decoded.frame.code),
                       evidence.decoded.frame.bit_length, evidence.decoded.frame.protocol,
                       evidence.decoded.estimated_pulse_us, evidence.decoded.observed_repeats);
}

void Stage28ServiceConsoleSystemCommands::handleRtcSetUnix(const ServiceConsoleCommand& command,
                                                           std::uint64_t now_ms) noexcept {
  if (!clock_.setUnixTimeUtc(command.unix_time_s)) {
    sink_.writeFormatted("rtc_set_utc ok=0 requested_unix_s=%llu reason=write_failed\r\n",
                         static_cast<unsigned long long>(command.unix_time_s));
    return;
  }

  ClimateWallClockSnapshot readback{};
  if (!clock_.sample(now_ms, readback) || !readback.valid) {
    sink_.writeFormatted("rtc_set_utc ok=0 requested_unix_s=%llu reason=readback_untrusted\r\n",
                         static_cast<unsigned long long>(command.unix_time_s));
    return;
  }

  const std::uint64_t delta_s = readback.unix_time_s >= command.unix_time_s
                                    ? readback.unix_time_s - command.unix_time_s
                                    : command.unix_time_s - readback.unix_time_s;
  if (delta_s > 1U) {
    sink_.writeFormatted("rtc_set_utc ok=0 requested_unix_s=%llu readback_unix_s=%llu delta_s=%llu "
                         "reason=readback_mismatch\r\n",
                         static_cast<unsigned long long>(command.unix_time_s),
                         static_cast<unsigned long long>(readback.unix_time_s),
                         static_cast<unsigned long long>(delta_s));
    return;
  }

  EuropeWarsawLocalTime local{};
  const bool local_valid = resolveEuropeWarsawLocalTime(readback.unix_time_s, local);
  sink_.writeFormatted("rtc_set_utc ok=1 requested_unix_s=%llu readback_unix_s=%llu delta_s=%llu "
                       "trusted=1 local_valid=%d",
                       static_cast<unsigned long long>(command.unix_time_s),
                       static_cast<unsigned long long>(readback.unix_time_s),
                       static_cast<unsigned long long>(delta_s), local_valid);
  if (local_valid) {
    sink_.writeFormatted(" local=%04u-%02u-%02uT%02u:%02u:%02u offset_s=%ld dst=%d",
                         static_cast<unsigned>(local.year), static_cast<unsigned>(local.month),
                         static_cast<unsigned>(local.day), static_cast<unsigned>(local.hour),
                         static_cast<unsigned>(local.minute), static_cast<unsigned>(local.second),
                         static_cast<long>(local.utc_offset_seconds), local.daylight_saving);
  }
  sink_.writeText("\r\n");
}

} // namespace growbox::app::climate_io::runtime
