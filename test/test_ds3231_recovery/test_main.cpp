#include "climate/input/rtc/Ds3231ClockSource.h"
#include "climate/input/rtc/Ds3231Codec.h"

#include <algorithm>
#include <array>
#include <cstdlib>

using namespace growbox::app::climate_io;
using namespace growbox::app::climate_io::native;

namespace {
int fake_device;
constexpr std::uint64_t utc = 1796000000U;
std::array<std::uint8_t, 7> registers{};
std::uint8_t status{};
unsigned operations{};
unsigned fail_at{};
bool ignore_time_write{};
bool ignore_status_write{};
bool automatic{true};

void check(bool value) {
  if (!value)
    std::abort();
}

void reset(std::uint8_t initial_status = 0x80U) {
  check(encodeDs3231UtcTime(utc - 10U, registers));
  status = initial_status;
  operations = 0U;
  fail_at = 0U;
  ignore_time_write = false;
  ignore_status_write = false;
  automatic = true;
}

bool failure(i2c_master_dev_handle_t device, int timeout_ms, bool read) {
  check(device == &fake_device);
  check(timeout_ms == 50 || (!automatic && timeout_ms == 1000));
  (void)read;
  return ++operations == fail_at;
}

void expectUntrusted(Ds3231ClockSource& source) {
  fail_at = 0U;
  ClimateWallClockSnapshot value{};
  check(source.sample(2000U, value));
  check(!value.valid && value.unix_time_s == 0U && !source.trusted());
}
} // namespace

namespace growbox::app::climate_io::native {
NativeI2cBus::~NativeI2cBus() = default;
esp_err_t NativeI2cBus::addDevice(std::uint8_t address, std::uint32_t clock_hz,
                                  i2c_master_dev_handle_t& device) noexcept {
  check(address == 0x68U && clock_hz == 100000U);
  device = &fake_device;
  return ESP_OK;
}
} // namespace growbox::app::climate_io::native

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const std::uint8_t* data,
                              std::size_t size, int timeout_ms) {
  if (failure(device, timeout_ms, false))
    return -1;
  if (size == 8U && data[0] == 0U) {
    if (!ignore_time_write)
      std::copy_n(data + 1U, registers.size(), registers.begin());
  } else {
    check(size == 2U && data[0] == 0x0FU);
    if (!ignore_status_write)
      status = data[1];
  }
  return ESP_OK;
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const std::uint8_t* request,
                                      std::size_t request_size, std::uint8_t* data,
                                      std::size_t size, int timeout_ms) {
  check(request_size == 1U);
  if (failure(device, timeout_ms, true))
    return -1;
  if (*request == 0U) {
    check(size == registers.size());
    std::copy(registers.begin(), registers.end(), data);
  } else {
    check(*request == 0x0FU && size == 1U);
    *data = status;
  }
  return ESP_OK;
}

int main() {
  NativeI2cBus bus(1, 2);
  {
    reset(0x83U);
    Ds3231ClockSource source;
    check(source.begin(bus) && operations == 0U);
    ClimateWallClockSnapshot value{};
    check(source.sample(1000U, value) && !value.valid);
    operations = 0U;
    check(source.synchronizeUnixTimeUtc(utc, 1100U));
    check(operations == 5U && status == 0x03U && source.trusted());
    check(source.successfulWriteCount() == 1U && source.writeErrorCount() == 0U);
    check(source.lastTrustedUnixTimeS() == utc);
    check(source.sample(2000U, value) && value.valid && value.unix_time_s == utc);
  }
  // With OSF clear, a correction needs only four transactions.
  {
    reset(0x03U);
    Ds3231ClockSource source;
    check(source.begin(bus));
    check(source.synchronizeUnixTimeUtc(utc, 1000U));
    check(operations == 4U && status == 0x03U && source.trusted());
  }
  // Inject failure at every transaction in the five-operation recovery path.
  for (unsigned fail = 1U; fail <= 5U; ++fail) {
    reset();
    Ds3231ClockSource source;
    check(source.begin(bus));
    fail_at = fail;
    check(!source.synchronizeUnixTimeUtc(utc, 1000U));
    check(!source.trusted());
    expectUntrusted(source);
    // A verified fresh recovery may clear the failed-sync latch.
    check(source.synchronizeUnixTimeUtc(utc, 3000U));
    check(source.trusted() && source.lastTrustedUnixTimeS() == utc);
  }
  {
    reset();
    Ds3231ClockSource source;
    check(source.begin(bus));
    ignore_time_write = true;
    check(!source.synchronizeUnixTimeUtc(utc, 1000U));
    check(status == 0U);
    expectUntrusted(source);
    ignore_time_write = false;
    check(source.synchronizeUnixTimeUtc(utc, 3000U));
  }
  {
    reset();
    Ds3231ClockSource source;
    check(source.begin(bus));
    ignore_status_write = true;
    check(!source.synchronizeUnixTimeUtc(utc, 1000U));
    check(status == 0x80U);
    expectUntrusted(source);
    ignore_status_write = false;
    automatic = false;
    check(source.setUnixTimeUtc(utc));
    check(!source.trusted()); // Manual write still requires a subsequent read.
    ClimateWallClockSnapshot value{};
    check(source.sample(3000U, value) && value.valid && value.unix_time_s == utc);
  }
}
