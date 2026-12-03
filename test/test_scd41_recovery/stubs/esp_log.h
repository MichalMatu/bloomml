#pragma once
#define ESP_LOGI(tag, ...)                                                                         \
  do {                                                                                             \
    (void)(tag);                                                                                   \
  } while (false)
#define ESP_LOGW(tag, ...)                                                                         \
  do {                                                                                             \
    (void)(tag);                                                                                   \
  } while (false)
