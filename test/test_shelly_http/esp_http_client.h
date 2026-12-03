#pragma once
#include <stdbool.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
enum esp_http_client_event_id_t { HTTP_EVENT_ON_DATA };
enum esp_http_client_method_t { HTTP_METHOD_POST };
struct esp_http_client_event_t {
  esp_http_client_event_id_t event_id;
  void* user_data;
  void* data;
  int data_len;
};
struct esp_http_client_config_t {
  const char* url;
  esp_http_client_method_t method;
  int timeout_ms;
  bool disable_auto_redirect;
  int max_authorization_retries;
  bool keep_alive_enable;
  esp_err_t (*event_handler)(esp_http_client_event_t*);
  void* user_data;
};
typedef void* esp_http_client_handle_t;
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t*);
esp_err_t esp_http_client_set_header(esp_http_client_handle_t, const char*, const char*);
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t, const char*, int);
esp_err_t esp_http_client_perform(esp_http_client_handle_t);
int esp_http_client_get_status_code(esp_http_client_handle_t);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t);
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t);
