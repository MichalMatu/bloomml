#include "climate/input/sensors/Scd41InsideSource.h"

#include <cassert>
#include <cstdint>

extern "C" {
#include "growbox_sensirion_i2c_hal.h"
#include "scd4x_i2c.h"
#include "sensirion_i2c_hal.h"
}

using growbox::app::climate_io::InsideEnvironmentSnapshot;
using growbox::app::climate_io::native::NativeI2cBus;
using growbox::app::climate_io::native::Scd41InsideSource;

namespace {
int fake_device;
bool ready = false;
std::int16_t ready_error = 0;
std::int16_t read_error = 0;
std::uint16_t co2_value = 800;
unsigned starts = 0;
unsigned polls = 0;
unsigned reads = 0;
} // namespace

namespace growbox::app::climate_io::native {
NativeI2cBus::~NativeI2cBus() = default;
esp_err_t NativeI2cBus::addDevice(std::uint8_t address, std::uint32_t clock_hz,
                                  i2c_master_dev_handle_t& device) noexcept {
  assert(address == 0x62U && clock_hz == 100000U);
  device = &fake_device;
  return ESP_OK;
}
} // namespace growbox::app::climate_io::native

extern "C" {
void growbox_sensirion_i2c_bind_device(i2c_master_dev_handle_t device) {
  assert(device == &fake_device);
}
void sensirion_i2c_hal_init() {}
void scd4x_init(uint8_t address) {
  assert(address == 0x62U);
}
int16_t scd4x_wake_up() {
  return 0;
}
int16_t scd4x_stop_periodic_measurement() {
  return 0;
}
int16_t scd4x_reinit() {
  return 0;
}
int16_t scd4x_start_periodic_measurement() {
  ++starts;
  return 0;
}
int16_t scd4x_get_data_ready_status(bool* output) {
  ++polls;
  *output = ready;
  return ready_error;
}
int16_t scd4x_read_measurement(uint16_t* co2, int32_t* temperature, int32_t* humidity) {
  ++reads;
  *co2 = co2_value;
  *temperature = 24000;
  *humidity = 58000;
  return read_error;
}
}

int main() {
  NativeI2cBus bus(1, 2);
  Scd41InsideSource source;
  InsideEnvironmentSnapshot output{};
  assert(source.begin(bus));
  assert(starts == 1U);
  assert(!source.cachedSample(999U, output));
  assert(polls == 0U && reads == 0U);

  // Initial outage, exact timeout, only one recovery before a good measurement.
  assert(!source.sample(1000U, output));
  assert(!source.sample(1000U, output));
  assert(polls == 1U && reads == 0U);
  assert(!source.sample(30999U, output));
  assert(starts == 1U);
  assert(!source.sample(31000U, output));
  assert(starts == 2U && source.recoveryAttemptCount() == 1U);
  assert(!source.sample(61000U, output));
  assert(starts == 2U);

  ready = true;
  read_error = -1;
  assert(!source.sample(62000U, output));
  read_error = 0;
  co2_value = 0U;
  assert(!source.sample(63000U, output));
  ready = false;
  assert(!source.sample(94000U, output));
  assert(starts == 2U);

  // A genuinely fresh sample rearms the next outage.
  ready = true;
  co2_value = 800U;
  assert(source.sample(95000U, output));
  assert(output.co2_ppm.age_ms == 0U);
  assert(source.successfulMeasurementCount() == 1U);
  // Cache reads must not turn a future measurement into fresh evidence.
  assert(!source.cachedSample(94999U, output));
  assert(!output.co2_ppm.valid);
  assert(!output.air_temperature_c.valid);
  assert(!output.relative_humidity_pct.valid);
  assert(source.cachedSample(95000U, output));
  assert(output.co2_ppm.age_ms == 0U);
  const auto polls_before = polls;
  const auto reads_before = reads;
  co2_value = 900U;
  assert(source.sample(95000U, output));
  assert(output.co2_ppm.value == 800.0F);
  assert(polls == polls_before && reads == reads_before);
  assert(source.successfulMeasurementCount() == 1U);
  assert(source.cachedSample(124999U, output));
  assert(output.co2_ppm.age_ms == 29999U && output.co2_ppm.value == 800.0F);
  assert(source.cachedSample(125000U, output));
  assert(output.co2_ppm.age_ms == 30000U);
  assert(polls == polls_before && reads == reads_before);
  assert(starts == 2U && source.recoveryAttemptCount() == 1U);
  ready = false;
  assert(source.sample(124999U, output));
  assert(output.co2_ppm.age_ms == 29999U);
  assert(starts == 2U);
  assert(source.sample(125000U, output));
  assert(output.co2_ppm.age_ms == 30000U);
  assert(starts == 3U && source.recoveryAttemptCount() == 2U);
  assert(source.sample(185000U, output));
  assert(output.co2_ppm.age_ms == 90000U);
  assert(starts == 3U);

  // Readiness errors and invalid data do not reset the successful sample time.
  ready_error = -1;
  assert(source.sample(186000U, output));
  assert(output.co2_ppm.age_ms == 91000U);
  const auto error_polls = polls;
  const auto errors = source.readErrorCount();
  assert(source.sample(186000U, output));
  assert(polls == error_polls && source.readErrorCount() == errors);
  assert(!source.available());

  ready_error = 0;
  ready = true;
  co2_value = 0U;
  assert(source.sample(187000U, output));
  assert(output.co2_ppm.age_ms == 92000U);
  ready = false;
  assert(source.sample(220000U, output));
  assert(starts == 3U);

  ready = true;
  co2_value = 900U;
  assert(source.sample(221000U, output));
  assert(output.co2_ppm.age_ms == 0U && output.co2_ppm.value == 900.0F);
  ready = false;
  assert(source.sample(251000U, output));
  assert(starts == 4U && source.recoveryAttemptCount() == 3U);
  assert(source.successfulMeasurementCount() == 2U);
}
