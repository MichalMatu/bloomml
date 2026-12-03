#pragma once
#include "esp_err.h"

using i2c_master_bus_handle_t = void*;
using i2c_master_dev_handle_t = void*;
inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t) {
  return ESP_OK;
}
