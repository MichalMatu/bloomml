#include "climate/input/ble/BleClimateState.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>

using growbox::app::climate_io::native::BleClimateIngestResult;
using growbox::app::climate_io::native::BleClimateReading;
using growbox::app::climate_io::native::BleClimateState;

namespace {

bool closeEnough(float left, float right) {
  return std::fabs(left - right) < 0.001F;
}

constexpr std::array<std::uint8_t, 6> kTp357NimbleAddress{
    {0x20U, 0x76U, 0x0FU, 0x8DU, 0x5FU, 0xF7U}};
constexpr std::array<std::uint8_t, 6> kXiaomiNimbleAddress{
    {0xCDU, 0x24U, 0x4FU, 0x38U, 0xC1U, 0xA4U}};
constexpr std::array<std::uint8_t, 6> kWrongAddress{{0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U}};

constexpr std::array<std::uint8_t, 27> kTp357Advertisement{{
    0x02U, 0x01U, 0x06U, 0x0EU, 0x08U, 'T',   'P',   '3',   '5',   '7',   'S',   ' ',   '(',   '7',
    '6',   '2',   '0',   ')',   0x08U, 0xFFU, 0xC2U, 0xECU, 0x00U, 0x4AU, 0x22U, 0x0BU, 0x01U,
}};

constexpr std::array<std::uint8_t, 14> kXiaomiAdvertisement{{
    0x02U,
    0x01U,
    0x06U,
    0x0AU,
    0x16U,
    0xD2U,
    0xFCU,
    0x40U,
    0x02U,
    0xC4U,
    0x09U,
    0x03U,
    0xAEU,
    0x15U,
}};

void testExactIdentityRoutesBothSensors() {
  BleClimateState state;
  assert(state.configure("F7:5F:8D:0F:76:20", "A4:C1:38:4F:24:CD"));

  assert(state.ingestNimbleAdvertisement(kWrongAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         500U) == BleClimateIngestResult::Ignored);
  assert(state.tp357LastPacketSeenMs() == 0U);

  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         1000U) == BleClimateIngestResult::MeasurementAccepted);
  BleClimateReading tp357{};
  assert(state.sampleTp357(1250U, tp357));
  assert(closeEnough(tp357.temperature_c, 23.6F));
  assert(closeEnough(tp357.relative_humidity_pct, 74.0F));
  assert(tp357.has_battery);
  assert(tp357.battery_pct == 100U);
  assert(tp357.packet_seen_ms == 1000U);
  assert(tp357.valid_measurement_ms == 1000U);
  assert(tp357.age_ms == 250U);
  assert(state.tp357PacketCount() == 1U);
  assert(state.tp357AcceptedCount() == 1U);
  assert(state.tp357RejectedCount() == 0U);

  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), kXiaomiAdvertisement.data(),
                                         kXiaomiAdvertisement.size(),
                                         3000U) == BleClimateIngestResult::MeasurementAccepted);
  BleClimateReading xiaomi{};
  assert(state.sampleXiaomi(3400U, xiaomi));
  assert(closeEnough(xiaomi.temperature_c, 25.0F));
  assert(closeEnough(xiaomi.relative_humidity_pct, 55.5F));
  assert(xiaomi.packet_seen_ms == 3000U);
  assert(xiaomi.valid_measurement_ms == 3000U);
  assert(xiaomi.age_ms == 400U);
  // An asynchronous measurement newer than the caller's capture time is
  // not a zero-age observation of that earlier capture.
  assert(!state.sampleTp357(999U, tp357));
  assert(!state.sampleXiaomi(2999U, xiaomi));
  assert(state.sampleTp357(1000U, tp357) && tp357.age_ms == 0U);
  assert(state.sampleXiaomi(3000U, xiaomi) && xiaomi.age_ms == 0U);
  assert(state.xiaomiPacketCount() == 1U);
  assert(state.xiaomiAcceptedCount() == 1U);
  assert(state.xiaomiRejectedCount() == 0U);
}

void testRejectedPacketsDoNotRefreshMeasurementFreshness() {
  BleClimateState state;
  assert(state.configure("F7:5F:8D:0F:76:20", "A4:C1:38:4F:24:CD"));
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         1000U) == BleClimateIngestResult::MeasurementAccepted);

  constexpr std::array<std::uint8_t, 3> malformed_tp357{{0x08U, 0xFFU, 0xC2U}};
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), malformed_tp357.data(),
                                         malformed_tp357.size(),
                                         2000U) == BleClimateIngestResult::PacketRejected);
  assert(state.tp357LastPacketSeenMs() == 2000U);
  assert(state.tp357LastValidMeasurementMs() == 1000U);
  assert(state.tp357PacketCount() == 2U);
  assert(state.tp357AcceptedCount() == 1U);
  assert(state.tp357RejectedCount() == 1U);
  BleClimateReading tp357{};
  assert(state.sampleTp357(2500U, tp357));
  assert(tp357.age_ms == 1500U);

  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), kXiaomiAdvertisement.data(),
                                         kXiaomiAdvertisement.size(),
                                         3000U) == BleClimateIngestResult::MeasurementAccepted);
  constexpr std::array<std::uint8_t, 5> encrypted_xiaomi{{0x04U, 0x16U, 0xD2U, 0xFCU, 0x41U}};
  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), encrypted_xiaomi.data(),
                                         encrypted_xiaomi.size(),
                                         4000U) == BleClimateIngestResult::PacketRejected);
  assert(state.xiaomiLastPacketSeenMs() == 4000U);
  assert(state.xiaomiLastValidMeasurementMs() == 3000U);
  assert(state.xiaomiPacketCount() == 2U);
  assert(state.xiaomiAcceptedCount() == 1U);
  assert(state.xiaomiRejectedCount() == 1U);
}

void testMetadataDoesNotRefreshClimate() {
  BleClimateState state;
  assert(state.configure("B8:59:CE:33:87:38", "A4:C1:38:4F:24:CD"));
  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), kXiaomiAdvertisement.data(),
                                         kXiaomiAdvertisement.size(),
                                         1000U) == BleClimateIngestResult::MeasurementAccepted);
  constexpr std::array<std::uint8_t, 14> metadata{
      {13, 0x16, 0xd2, 0xfc, 0x40, 0x00, 0xce, 0x0c, 0xb4, 0x0f, 0x10, 0x00, 0x11, 0x01}};
  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), metadata.data(),
                                         metadata.size(),
                                         32000U) == BleClimateIngestResult::PacketRejected);
  BleClimateReading reading{};
  assert(state.sampleXiaomi(32000U, reading));
  assert(reading.valid_measurement_ms == 1000U && reading.age_ms == 31000U);
  assert(reading.packet_seen_ms == 32000U && state.xiaomiAcceptedCount() == 1U);
  assert(closeEnough(reading.temperature_c, 25.0F));
  assert(closeEnough(reading.relative_humidity_pct, 55.5F));
}

void testCoherentDiagnosticSnapshot() {
  BleClimateState state;
  assert(state.configure("F7:5F:8D:0F:76:20", "A4:C1:38:4F:24:CD"));
  growbox::app::climate_io::native::BleClimateDiagnosticSnapshot diag{};
  state.readDiagnostics(100U, diag);
  assert(!diag.tp357.sampled && !diag.xiaomi.sampled);
  assert(diag.tp357.packets == 0U && diag.xiaomi.packets == 0U);
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         1000U) == BleClimateIngestResult::MeasurementAccepted);
  constexpr std::array<std::uint8_t, 3> malformed{{0x08U, 0xFFU, 0xC2U}};
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), malformed.data(),
                                         malformed.size(),
                                         2000U) == BleClimateIngestResult::PacketRejected);
  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), kXiaomiAdvertisement.data(),
                                         kXiaomiAdvertisement.size(),
                                         2100U) == BleClimateIngestResult::MeasurementAccepted);
  state.readDiagnostics(2500U, diag);
  assert(diag.tp357.sampled && diag.xiaomi.sampled);
  assert(diag.tp357.packets == 2U && diag.tp357.accepted == 1U && diag.tp357.rejected == 1U);
  assert(diag.tp357.reading.age_ms == 1500U);
  assert(diag.xiaomi.packets == 1U && diag.xiaomi.accepted == 1U && diag.xiaomi.rejected == 0U &&
         diag.xiaomi.reading.age_ms == 400U);
  assert(closeEnough(diag.tp357.reading.temperature_c, 23.6F));
  assert(closeEnough(diag.xiaomi.reading.temperature_c, 25.0F));
  assert(!state.configure("invalid", "invalid"));
  state.readDiagnostics(2600U, diag);
  assert(!diag.tp357.sampled && !diag.xiaomi.sampled);
  assert(diag.tp357.packets == 0U && diag.xiaomi.packets == 0U);
  assert(diag.tp357.reading.valid_measurement_ms == 0U);
}

void testFrameCaptureRacePreservesRealAgeAndStrictSafetyRead() {
  BleClimateState state;
  assert(state.configure("F7:5F:8D:0F:76:20", "A4:C1:38:4F:24:CD"));
  BleClimateReading reading{};
  const auto accept = [&](const auto& address, const auto& packet, std::uint64_t at) {
    assert(state.ingestNimbleAdvertisement(address.data(), packet.data(), packet.size(), at) ==
           BleClimateIngestResult::MeasurementAccepted);
  };
  accept(kTp357NimbleAddress, kTp357Advertisement, 1000U);
  accept(kXiaomiNimbleAddress, kXiaomiAdvertisement, 2000U);
  accept(kTp357NimbleAddress, kTp357Advertisement, 32001U);
  accept(kXiaomiNimbleAddress, kXiaomiAdvertisement, 32002U);
  // A sample received after the cycle timestamp is not evidence at that time.
  assert(!state.sampleTp357(32000U, reading));
  assert(!state.sampleXiaomi(32000U, reading));
  // The ordinary frame can preserve the genuine previous reading and its age.
  // A stale previous sample remains stale (no age clamping or refresh).
  assert(state.sampleFrameTp357(32000U, reading));
  assert(reading.valid_measurement_ms == 1000U && reading.age_ms == 31000U);
  assert(state.sampleFrameXiaomi(32000U, reading));
  assert(reading.valid_measurement_ms == 2000U && reading.age_ms == 30000U);
  assert(!state.sampleFrameTp357(999U, reading));
  assert(!state.sampleFrameXiaomi(1999U, reading));
  assert(state.sampleFrameTp357(32001U, reading) && reading.age_ms == 0U);
  accept(kTp357NimbleAddress, kTp357Advertisement, 32003U);
  assert(state.sampleFrameTp357(32002U, reading) && reading.valid_measurement_ms == 32001U &&
         reading.age_ms == 1U);
  assert(!state.sampleFrameTp357(32000U, reading));
  constexpr std::array<std::uint8_t, 3> malformed{{0x08U, 0xFFU, 0xC2U}};
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), malformed.data(),
                                         malformed.size(),
                                         33000U) == BleClimateIngestResult::PacketRejected);
  assert(state.sampleFrameTp357(34000U, reading) && reading.valid_measurement_ms == 32003U &&
         reading.age_ms == 1997U);
  assert(!state.configure("invalid", "invalid"));
  assert(!state.sampleFrameTp357(34000U, reading));
}

void testLiveSafetyReadUsesActualCaptureTime() {
  BleClimateState state;
  assert(state.configure("F7:5F:8D:0F:76:20", "A4:C1:38:4F:24:CD"));
  BleClimateReading reading{};
  assert(!state.sampleTp357(1000U, reading));
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         1000U) == BleClimateIngestResult::MeasurementAccepted);
  auto hot = kTp357Advertisement;
  hot[21] = 0x2CU; // 30.0 C, raw 300 tenths, little endian
  hot[22] = 0x01U;
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), hot.data(), hot.size(),
                                         2001U) == BleClimateIngestResult::MeasurementAccepted);
  // Old safety path incorrectly queried at the earlier frame timestamp.
  assert(!state.sampleTp357(2000U, reading));
  // Frame fallback is NOT the safety fix: it would hide the new hot sample.
  assert(state.sampleFrameTp357(2000U, reading));
  assert(closeEnough(reading.temperature_c, 23.6F));
  // Actual live capture time, while the ingest lock is held, sees the hot
  // sample and its genuine age. No previous-value fallback or age clamping.
  assert(state.sampleTp357(2002U, reading));
  assert(closeEnough(reading.temperature_c, 30.0F));
  assert(reading.valid_measurement_ms == 2001U && reading.age_ms == 1U);
  assert(state.sampleTp357(32002U, reading) && reading.age_ms == 30001U);
  assert(!state.sampleTp357(2000U, reading));
  assert(!state.configure("invalid", "invalid"));
  assert(!state.sampleTp357(32003U, reading));
}

void testReplacementSensorIdentityAndFreshness() {
  BleClimateState state;
  assert(state.configure("B8:59:CE:33:87:38", "A4:C1:38:4F:24:CD"));
  constexpr std::array<std::uint8_t, 6> replacement{{0x38U, 0x87U, 0x33U, 0xCEU, 0x59U, 0xB8U}};
  constexpr std::array<std::uint8_t, 8> captured_tp357{
      {0x07U, 0xFFU, 0xC2U, 0xDDU, 0x00U, 0x26U, 0x02U, 0x2CU}};
  BleClimateReading reading{};
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         1000U) == BleClimateIngestResult::Ignored);
  assert(!state.sampleTp357(1000U, reading));
  assert(state.ingestNimbleAdvertisement(replacement.data(), captured_tp357.data(),
                                         captured_tp357.size(),
                                         2000U) == BleClimateIngestResult::MeasurementAccepted);
  assert(state.sampleTp357(2000U, reading));
  assert(closeEnough(reading.temperature_c, 22.1F));
  assert(closeEnough(reading.relative_humidity_pct, 38.0F));
  assert(reading.has_battery && reading.battery_pct == 100U);
  assert(state.ingestNimbleAdvertisement(kTp357NimbleAddress.data(), kTp357Advertisement.data(),
                                         kTp357Advertisement.size(),
                                         32000U) == BleClimateIngestResult::Ignored);
  assert(state.sampleTp357(33000U, reading));
  assert(reading.valid_measurement_ms == 2000U && reading.age_ms == 31000U);
  assert(state.tp357AcceptedCount() == 1U);
  assert(state.ingestNimbleAdvertisement(kXiaomiNimbleAddress.data(), kXiaomiAdvertisement.data(),
                                         kXiaomiAdvertisement.size(),
                                         34000U) == BleClimateIngestResult::MeasurementAccepted);
  assert(state.sampleXiaomi(34000U, reading));
  assert(closeEnough(reading.temperature_c, 25.0F));
}

void testEarlyFilterMatchesOnlyConfiguredIdentities() {
  BleClimateState state;
  constexpr std::array<std::uint8_t, 6> replacement{{0x38U, 0x87U, 0x33U, 0xCEU, 0x59U, 0xB8U}};
  assert(!state.isConfiguredTarget(replacement.data()));
  assert(state.configure("B8:59:CE:33:87:38", "A4:C1:38:4F:24:CD"));
  assert(state.isConfiguredTarget(replacement.data()));
  assert(state.isConfiguredTarget(kXiaomiNimbleAddress.data()));
  assert(!state.isConfiguredTarget(kTp357NimbleAddress.data()));
  assert(!state.isConfiguredTarget(nullptr));
  for (unsigned i = 0; i < 100; ++i) {
    auto unrelated = kWrongAddress;
    unrelated[0] = static_cast<std::uint8_t>(i);
    assert(!state.isConfiguredTarget(unrelated.data()));
  }
  assert(state.tp357PacketCount() == 0U && state.xiaomiPacketCount() == 0U);
  assert(!state.configure("invalid", "invalid"));
  assert(!state.isConfiguredTarget(replacement.data()));
}

void testInvalidConfigurationIsRejected() {
  BleClimateState state;
  assert(!state.configure("F7:5F:8D:0F:76:20", "F7:5F:8D:0F:76:20"));
  assert(!state.configured());
  assert(!state.configure("invalid", "A4:C1:38:4F:24:CD"));
}

} // namespace

int main() {
  testExactIdentityRoutesBothSensors();
  testRejectedPacketsDoNotRefreshMeasurementFreshness();
  testMetadataDoesNotRefreshClimate();
  testCoherentDiagnosticSnapshot();
  testFrameCaptureRacePreservesRealAgeAndStrictSafetyRead();
  testLiveSafetyReadUsesActualCaptureTime();
  testReplacementSensorIdentityAndFreshness();
  testEarlyFilterMatchesOnlyConfiguredIdentities();
  testInvalidConfigurationIsRejected();
  return 0;
}
