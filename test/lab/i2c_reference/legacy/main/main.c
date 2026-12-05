#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdint.h>
static const char* TAG = "I2C_LEGACY_REF";
static void levels(const char* stage) {
  ESP_LOGI(TAG, "%s sda=%d scl=%d", stage, gpio_get_level(GPIO_NUM_21),
           gpio_get_level(GPIO_NUM_38));
}
void app_main(void) {
  const uint32_t speeds[] = {100000, 50000};
  const uint8_t addresses[] = {0x62, 0x68};
  for (unsigned s = 0; s < 2; ++s) {
    i2c_config_t cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = GPIO_NUM_21,
        .scl_io_num = GPIO_NUM_38,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = speeds[s],
    };
    esp_err_t rc = i2c_param_config(I2C_NUM_0, &cfg);
    if (rc == ESP_OK)
      rc = i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);
    ESP_LOGI(TAG, "speed=%lu begin=%s", (unsigned long)speeds[s], esp_err_to_name(rc));
    if (rc != ESP_OK)
      continue;
    vTaskDelay(pdMS_TO_TICKS(100));
    levels("idle");
    for (unsigned i = 0; i < 2; ++i) {
      i2c_cmd_handle_t cmd = i2c_cmd_link_create();
      if (!cmd)
        continue;
      i2c_master_start(cmd);
      i2c_master_write_byte(cmd, addresses[i] << 1, true);
      i2c_master_stop(cmd);
      rc = i2c_master_cmd_begin(I2C_NUM_0, cmd, pdMS_TO_TICKS(100));
      i2c_cmd_link_delete(cmd);
      ESP_LOGI(TAG, "speed=%lu probe=0x%02x result=%s", (unsigned long)speeds[s], addresses[i],
               esp_err_to_name(rc));
      levels("immediate");
      vTaskDelay(pdMS_TO_TICKS(100));
      levels("settled");
      if (addresses[i] == 0x68 && rc == ESP_OK) {
        uint8_t reg = 0, data[7] = {0};
        rc = i2c_master_write_read_device(I2C_NUM_0, 0x68, &reg, 1, data, sizeof(data),
                                          pdMS_TO_TICKS(100));
        ESP_LOGI(TAG, "rtc_read=%s", esp_err_to_name(rc));
        if (rc == ESP_OK)
          ESP_LOG_BUFFER_HEX(TAG, data, sizeof(data));
      }
    }
    i2c_driver_delete(I2C_NUM_0);
  }
  ESP_LOGI(TAG, "REFERENCE_COMPLETE");
}
