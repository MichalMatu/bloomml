#pragma once
#include "esp_err.h"
#include <cstddef>
#include <cstdint>

using i2c_master_bus_handle_t = void*;
using i2c_master_dev_handle_t = void*;
inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t) {
  return ESP_OK;
}
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const std::uint8_t* data,
                              std::size_t size, int timeout_ms);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const std::uint8_t* request,
                                      std::size_t request_size, std::uint8_t* data,
                                      std::size_t size, int timeout_ms);
