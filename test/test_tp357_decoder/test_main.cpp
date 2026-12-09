#include "climate/input/ble/Tp357Decoder.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>

using growbox::app::climate_io::native::decodeTp357Advertisement;
using growbox::app::climate_io::native::Tp357DecodeStatus;
using growbox::app::climate_io::native::Tp357Measurement;

namespace {

bool closeEnough(float left, float right) {
  return std::fabs(left - right) < 0.001F;
}

void testRealHardwareFrameOffsetZeroFallback() {
  constexpr std::array<std::uint8_t, 27> advertisement{{
      0x02U, 0x01U, 0x06U, 0x0EU, 0x08U, 'T',   'P',   '3',   '5',
      '7',   'S',   ' ',   '(',   '7',   '6',   '2',   '0',   ')',
      0x08U, 0xFFU, 0xC2U, 0xECU, 0x00U, 0x4AU, 0x22U, 0x0BU, 0x01U,
  }};
  Tp357Measurement decoded{};
  assert(decodeTp357Advertisement(advertisement.data(), advertisement.size(), decoded) ==
         Tp357DecodeStatus::Ok);
  assert(closeEnough(decoded.temperature_c, 23.6F));
  assert(closeEnough(decoded.relative_humidity_pct, 74.0F));
  assert(decoded.has_battery && decoded.battery_pct == 100U);
}

void testRealHardwareTemperatureChanges() {
  constexpr std::array<std::uint8_t, 27> advertisement{{
      0x02U, 0x01U, 0x06U, 0x0EU, 0x08U, 'T',   'P',   '3',   '5',
      '7',   'S',   ' ',   '(',   '7',   '6',   '2',   '0',   ')',
      0x08U, 0xFFU, 0xC2U, 0xEBU, 0x00U, 0x4AU, 0x22U, 0x0BU, 0x01U,
  }};
  Tp357Measurement decoded{};
  assert(decodeTp357Advertisement(advertisement.data(), advertisement.size(), decoded) ==
         Tp357DecodeStatus::Ok);
  assert(closeEnough(decoded.temperature_c, 23.5F));
}

void testLiteGraphOffsetTwoFixture() {
  constexpr std::array<std::uint8_t, 20> advertisement{{
      0x02U, 0x01U, 0x06U, 0x06U, 0x09U, 'T',   'P',   '3',   '5',   '7',
      0x09U, 0xFFU, 0x34U, 0x12U, 0x10U, 0xE8U, 0x00U, 0x32U, 0x64U, 0x00U,
  }};
  Tp357Measurement decoded{};
  assert(decodeTp357Advertisement(advertisement.data(), advertisement.size(), decoded) ==
         Tp357DecodeStatus::Ok);
  assert(closeEnough(decoded.temperature_c, 23.2F));
  assert(closeEnough(decoded.relative_humidity_pct, 50.0F));
  assert(decoded.has_battery && decoded.battery_pct == 100U);
}

void testBatteryCategoriesDoNotChangeClimateValidity() {
  std::array<std::uint8_t, 9> advertisement{
      {0x08U, 0xFFU, 0xC2U, 0xDDU, 0x00U, 0x25U, 0x02U, 0x0BU, 0x01U}};
  struct Case {
    std::uint8_t raw;
    bool known;
    std::uint8_t level;
  };
  constexpr std::array<Case, 8> cases{{{0U, true, 1U},
                                       {1U, true, 50U},
                                       {2U, true, 100U},
                                       {3U, false, 0U},
                                       {0x20U, true, 1U},
                                       {0x21U, true, 50U},
                                       {0x22U, true, 100U},
                                       {0x23U, false, 0U}}};
  for (const auto& c : cases) {
    advertisement[6] = c.raw;
    Tp357Measurement decoded{};
    assert(decodeTp357Advertisement(advertisement.data(), advertisement.size(), decoded) ==
           Tp357DecodeStatus::Ok);
    assert(closeEnough(decoded.temperature_c, 22.1F));
    assert(closeEnough(decoded.relative_humidity_pct, 37.0F));
    assert(decoded.has_battery == c.known && decoded.battery_pct == c.level);
  }
}

// Manufacturer payloads captured from all five physical TP357/TP357S
// thermometers on 2026-12-09; six distinct payloads, no invented values.
void testCapturedTp35xFrames() {
  struct Sample {
    std::array<std::uint8_t, 9> ad;
    std::size_t size;
    float temperature;
    float humidity;
    std::uint8_t battery;
  };
  const std::array<Sample, 6> samples{{
      {{{0x07, 0xff, 0xc2, 0xdd, 0x00, 0x26, 0x02, 0x2c, 0}}, 8, 22.1F, 38.0F, 100},
      {{{0x07, 0xff, 0xc2, 0xe0, 0x00, 0x25, 0x00, 0x2c, 0}}, 8, 22.4F, 37.0F, 1},
      {{{0x07, 0xff, 0xc2, 0xdd, 0x00, 0x27, 0x02, 0x2c, 0}}, 8, 22.1F, 39.0F, 100},
      {{{0x07, 0xff, 0xc2, 0xf8, 0x00, 0x1d, 0x01, 0x2c, 0}}, 8, 24.8F, 29.0F, 50},
      {{{0x07, 0xff, 0xc2, 0xf9, 0x00, 0x1d, 0x01, 0x2c, 0}}, 8, 24.9F, 29.0F, 50},
      {{{0x08, 0xff, 0xc2, 0xdb, 0x00, 0x25, 0x21, 0x0b, 0x01}}, 9, 21.9F, 37.0F, 50},
  }};
  for (const auto& sample : samples) {
    Tp357Measurement decoded{};
    assert(decodeTp357Advertisement(sample.ad.data(), sample.size, decoded) ==
           Tp357DecodeStatus::Ok);
    assert(closeEnough(decoded.temperature_c, sample.temperature));
    assert(closeEnough(decoded.relative_humidity_pct, sample.humidity));
    assert(decoded.has_battery && decoded.battery_pct == sample.battery);
  }
}

void testMalformedAndOutOfRangeAreRejected() {
  constexpr std::array<std::uint8_t, 4> truncated{{0x03U, 0xFFU, 0x01U, 0x02U}};
  Tp357Measurement decoded{};
  assert(decodeTp357Advertisement(truncated.data(), truncated.size(), decoded) ==
         Tp357DecodeStatus::MalformedAdvertisement);

  constexpr std::array<std::uint8_t, 7> invalid{{
      0x06U,
      0xFFU,
      0x00U,
      0xFFU,
      0x7FU,
      0x65U,
      0x65U,
  }};
  assert(decodeTp357Advertisement(invalid.data(), invalid.size(), decoded) ==
         Tp357DecodeStatus::OutOfRange);
}

} // namespace

int main() {
  testRealHardwareFrameOffsetZeroFallback();
  testRealHardwareTemperatureChanges();
  testLiteGraphOffsetTwoFixture();
  testBatteryCategoriesDoNotChangeClimateValidity();
  testCapturedTp35xFrames();
  testMalformedAndOutOfRangeAreRejected();
  return 0;
}
