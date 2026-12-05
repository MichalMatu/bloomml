#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdint.h>

static const char* TAG = "I2C_REFERENCE";
static void levels(const char* stage) {
  ESP_LOGI(TAG, "%s sda=%d scl=%d", stage, gpio_get_level(GPIO_NUM_21),
           gpio_get_level(GPIO_NUM_38));
}
void app_main(void) {
  // Same bus mapping and parameters as product. No other GPIO, Wi-Fi,
  // BLE, display, output, RF, NVS, or storage initialization.
  i2c_master_bus_config_t cfg = {
      .i2c_port = I2C_NUM_0,
      .sda_io_num = GPIO_NUM_21,
      .scl_io_num = GPIO_NUM_38,
      .clk_source = I2C_CLK_SRC_DEFAULT,
      .glitch_ignore_cnt = 7,
      .flags.enable_internal_pullup = true,
  };
  i2c_master_bus_handle_t bus = NULL;
  esp_err_t rc = i2c_new_master_bus(&cfg, &bus);
  ESP_LOGI(TAG, "begin=%s", esp_err_to_name(rc));
  if (rc != ESP_OK)
    return;
  vTaskDelay(pdMS_TO_TICKS(100));
  levels("idle");
  const uint8_t addresses[] = {0x62, 0x68};
  for (unsigned i = 0; i < sizeof(addresses); ++i) {
    levels("before");
    rc = i2c_master_probe(bus, addresses[i], 100);
    ESP_LOGI(TAG, "probe=0x%02x result=%s", addresses[i], esp_err_to_name(rc));
    levels("immediate");
    vTaskDelay(pdMS_TO_TICKS(100));
    levels("settled");
  }
  // Read RTC time registers only; never change time or oscillator state.
  i2c_device_config_t dev_cfg = {
      .dev_addr_length = I2C_ADDR_BIT_LEN_7,
      .device_address = 0x68,
      .scl_speed_hz = 100000,
  };
  i2c_master_dev_handle_t dev = NULL;
  rc = i2c_master_bus_add_device(bus, &dev_cfg, &dev);
  if (rc == ESP_OK) {
    uint8_t reg = 0, data[7] = {0};
    rc = i2c_master_transmit_receive(dev, &reg, 1, data, sizeof(data), 100);
    ESP_LOGI(TAG, "rtc_read=%s", esp_err_to_name(rc));
    if (rc == ESP_OK)
      ESP_LOG_BUFFER_HEX(TAG, data, sizeof(data));
    i2c_master_bus_rm_device(dev);
  }
  i2c_del_master_bus(bus);
  ESP_LOGI(TAG, "REFERENCE_COMPLETE");
}
