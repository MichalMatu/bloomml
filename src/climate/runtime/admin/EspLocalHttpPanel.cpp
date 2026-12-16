#include "climate/runtime/admin/EspLocalHttpPanel.h"
#include "climate/runtime/RuntimeBuildConfig.h"
#include "climate/runtime/admin/BleDiscoveryJson.h"

#include "climate/runtime/network/LocalWifiConfigRequest.h"
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <new>

namespace growbox::app::climate_io::runtime::admin {
namespace {
constexpr char kTag[] = "local_http";
bool isHexIdentity(std::string_view value, std::size_t length) noexcept {
  return value.size() == length &&
         value.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}
std::uint64_t nowMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}
} // namespace

bool EspLocalHttpPanel::begin() noexcept {
  if (task_)
    return false;
  assets_ = bloomml_native_admin_assets(count_);
  if (!assets_ || count_ == 0U || count_ > 32U || !findAsset("/") ||
      !isHexIdentity(bloomml_native_admin_source_sha256(), 64U) ||
      !isHexIdentity(bloomml_native_admin_package_sha256(), 64U))
    return false;
  // One HTTP-owned PSRAM scratch allocation, reused for each request.
  auto* const memory = heap_caps_malloc(sizeof(HttpScratch), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!memory) {
    ESP_LOGE(kTag, "PSRAM response allocation failed");
    return false;
  }
  scratch_ = new (memory) HttpScratch;
  if (profile_api_) {
    profile_wire_ = static_cast<char*>(
        heap_caps_malloc(kProfileRequestBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    auto* const readback_storage =
        heap_caps_malloc(sizeof(profile::EncodedIpoProfile), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (profile_wire_ && readback_storage) {
      configuration_readback_ = new (readback_storage) profile::EncodedIpoProfile;
    } else {
      heap_caps_free(profile_wire_);
      heap_caps_free(readback_storage);
      profile_wire_ = nullptr;
      profile_api_.reset();
      ESP_LOGE(kTag, "Configuration request PSRAM unavailable");
    }
  }
  if (xTaskCreate(entry, "local_http", taskStackBytes(), this, tskIDLE_PRIORITY + 1U, &task_) !=
      pdPASS) {
    heap_caps_free(profile_wire_);
    heap_caps_free(configuration_readback_);
    heap_caps_free(scratch_);
    profile_wire_ = nullptr;
    configuration_readback_ = nullptr;
    scratch_ = nullptr;
    return false;
  }
  ESP_LOGI(kTag, "HTTP response_psram_bytes=%u", static_cast<unsigned>(kResponseBytes));
  return true;
}

void EspLocalHttpPanel::entry(void* context) noexcept {
  auto& self = *static_cast<EspLocalHttpPanel*>(context);
  for (;;) {
    self.owner_.service([] { return true; }, [&] { return self.wifi_.listenerReadiness(); }, self);
    const auto ticks = pdMS_TO_TICKS(250U);
    vTaskDelay(ticks ? ticks : 1U);
  }
}

ServerStartResult EspLocalHttpPanel::start() noexcept {
  if (handle_)
    return ServerStartResult::Uncertain;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;
  config.stack_size = serverStackBytes();
  config.max_open_sockets = 3;
  config.max_uri_handlers = 4 + (profile_api_ ? 1 : 0);
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  if (rf_service_)
    ++config.max_uri_handlers;
#endif
  config.backlog_conn = 3;
  config.recv_wait_timeout = 2;
  config.send_wait_timeout = 2;
  config.max_req_hdr_len = 2048;
  config.max_uri_len = 128;
  config.uri_match_fn = httpd_uri_match_wildcard;
  config.lru_purge_enable = false;
  config.keep_alive_enable = false;
  if (httpd_start(&handle_, &config) != ESP_OK)
    return handle_ ? ServerStartResult::Uncertain : ServerStartResult::Absent;
  httpd_uri_t route{};
  route.uri = "/*";
  route.method = HTTP_GET;
  route.handler = dispatch;
  route.user_ctx = this;
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  route.uri = "/api/v1/network/config";
  route.method = HTTP_POST;
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  route.uri = "/api/v1/network/scan";
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  route.uri = "/api/v1/output/control";
  if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
    return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  if (profile_api_) {
    route.uri = "/api/v1/configuration";
    if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
      return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  }
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  if (rf_service_) {
    route.uri = "/api/v1/sockets";
    if (httpd_register_uri_handler(handle_, &route) != ESP_OK)
      return stop() ? ServerStartResult::Absent : ServerStartResult::Uncertain;
  }
#endif
  const auto ip = wifi_.listenerReadiness().ipv4;
  ESP_LOGI(kTag, "Panel: http://%u.%u.%u.%u/", ip[0], ip[1], ip[2], ip[3]);
  return ServerStartResult::Started;
}

bool EspLocalHttpPanel::stop() noexcept {
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  revokeRfCommand();
#endif
  if (!handle_)
    return true;
  if (httpd_stop(handle_) != ESP_OK)
    return false;
  handle_ = nullptr;
  (void)output_mailbox_.cancelQueued();
  (void)output_mailbox_.discardDone();
  profile_mailbox_.abandon();
  return true;
}

LocalRequestWindow EspLocalHttpPanel::requestWindow(const void* panel) noexcept {
  const auto& self = *static_cast<const EspLocalHttpPanel*>(panel);
  return {nowMs(),
          self.owner_.healthGate().admission([&] { return self.wifi_.listenerReadiness(); })};
}

std::uint64_t EspLocalHttpPanel::outputService(const void* panel) noexcept {
  return requestWindow(panel).service;
}

esp_err_t EspLocalHttpPanel::ownerOutputRequest(httpd_req_t& request,
                                                std::uint64_t service) noexcept {
  const auto fail = [&](const char* status) noexcept {
    if (httpd_resp_set_status(&request, status) != ESP_OK)
      return ESP_FAIL;
    return httpd_resp_sendstr(&request, "Output request unavailable");
  };
  char content_type[48]{};
  if (request.method != HTTP_POST || request.content_len != kOutputRequestBytes ||
      httpd_req_get_hdr_value_str(&request, "Content-Type", content_type, sizeof(content_type)) !=
          ESP_OK ||
      std::string_view(content_type) != "application/octet-stream")
    return fail("400 Bad Request");
  const auto expires = nowMs() + 3000U;
  std::array<char, kOutputRequestBytes> bytes{};
  std::size_t offset{};
  while (offset < bytes.size()) {
    if (nowMs() >= expires || outputService(this) != service)
      return fail("503 Service Unavailable");
    const auto count = httpd_req_recv(&request, bytes.data() + offset, bytes.size() - offset);
    if (count <= 0)
      return ESP_FAIL;
    offset += static_cast<std::size_t>(count);
  }
  output::OwnerOutputCommand command{};
  if (!decodeOutputRequest(std::string_view(bytes.data(), bytes.size()), command))
    return fail("400 Bad Request");
  command.deadline_ms = expires;
  (void)output_mailbox_.discardDone();
  const auto live = requestWindow(this);
  if (live.service != service || !output_mailbox_.submit(command, service, live.now_ms))
    return fail("503 Service Unavailable");
  while (nowMs() < expires && outputService(this) == service) {
    output::OwnerOutputResult result{};
    const auto collected = output_mailbox_.collect(service, nowMs(), result);
    if (collected == OwnerOutputCollect::Ready) {
      const bool accepted = result.status == output::OwnerOutputStatus::Accepted;
      // This response is an owner decision, never relay confirmation.
      const int size =
          std::snprintf(scratch_->response, kResponseBytes,
                        "{\"owner_status\":%u,\"intent_accepted\":%s,\"physical_confirmed\":false,"
                        "\"endpoint\":%u,\"revision\":\"%llu\"}",
                        static_cast<unsigned>(result.status), accepted ? "true" : "false",
                        static_cast<unsigned>(result.mode.endpoint),
                        static_cast<unsigned long long>(result.mode.revision));
      if (size <= 0 || static_cast<std::size_t>(size) >= kResponseBytes ||
          outputService(this) != service ||
          httpd_resp_set_status(&request, accepted ? "202 Accepted" : "409 Conflict") != ESP_OK ||
          httpd_resp_set_type(&request, "application/json") != ESP_OK)
        return ESP_FAIL;
      return httpd_resp_send(&request, scratch_->response, size);
    }
    if (collected == OwnerOutputCollect::Rejected)
      break;
    const auto ticks = pdMS_TO_TICKS(20U);
    vTaskDelay(ticks ? ticks : 1U);
  }
  (void)output_mailbox_.cancelQueued();
  (void)output_mailbox_.discardDone();
  return fail("503 Service Unavailable");
}

esp_err_t EspLocalHttpPanel::ownerProfileRequest(httpd_req_t& request,
                                                 std::uint64_t service) noexcept {
  const auto fail = [&](const char* status) noexcept {
    if (httpd_resp_set_status(&request, status) != ESP_OK)
      return ESP_FAIL;
    return httpd_resp_sendstr(&request, "Profile request unavailable");
  };
  char content_type[48]{};
  if (!profile_api_ || !profile_wire_)
    return fail("503 Service Unavailable");
  const bool read_saved = request.method == HTTP_GET;
  if (!read_saved && (request.method != HTTP_POST || request.content_len < kProfileHeaderBytes ||
                      request.content_len > kProfileRequestBytes ||
                      httpd_req_get_hdr_value_str(&request, "Content-Type", content_type,
                                                  sizeof(content_type)) != ESP_OK ||
                      std::string_view(content_type) != "application/octet-stream"))
    return fail("400 Bad Request");
  profile_mailbox_.discardDone();
  if (!profile_mailbox_.idle())
    return fail("503 Service Unavailable");
  // The HTTP producer can reuse the body buffer only after the previous
  // cycle releases it. Timed-out work may still be Running.
  const auto expires = nowMs() + 3000U;
  std::size_t offset{};
  while (offset < request.content_len) {
    if (nowMs() >= expires || outputService(this) != service)
      return fail("503 Service Unavailable");
    const auto count =
        httpd_req_recv(&request, profile_wire_ + offset, request.content_len - offset);
    if (count <= 0)
      return ESP_FAIL;
    offset += static_cast<std::size_t>(count);
  }
  IpoAdminRequest command{IpoAdminOperation::ReadSaved};
  if (!read_saved && !decodeProfileRequest(std::string_view(profile_wire_, offset), command))
    return fail("400 Bad Request");
  command.service = service;
  command.deadline_ms = expires;
  if (!profile_mailbox_.submit(command, requestWindow(this)))
    return fail("503 Service Unavailable");
  while (nowMs() < expires && outputService(this) == service) {
    IpoAdminResponse r{};
    const auto collected = profile_mailbox_.collect(requestWindow(this), r);
    if (collected == OwnerOutputCollect::Ready) {
      if (r.status == IpoAdminStatus::Denied)
        return fail("403 Forbidden");
      if (command.operation == IpoAdminOperation::ReadSaved) {
        if (!r.operation_accepted)
          return fail("409 Conflict");
        char generation[11]{};
        std::snprintf(generation, sizeof(generation), "%lu",
                      static_cast<unsigned long>(r.readback.stored_generation));
        if (httpd_resp_set_type(&request, "application/octet-stream") != ESP_OK ||
            httpd_resp_set_hdr(&request, "X-BloomML-Configuration-Generation", generation) !=
                ESP_OK)
          return ESP_FAIL;
        return httpd_resp_send(&request,
                               reinterpret_cast<const char*>(configuration_readback_->bytes.data()),
                               configuration_readback_->size);
      }
      const auto& p = r.preview;
      const auto& a = r.readback;
      int size = std::snprintf(
          scratch_->response, kResponseBytes,
          "{\"operation_accepted\":%s,\"runtime_quiesced\":%s,\"automation_requested\":%s,"
          "\"fault_locked\":%s,\"status\":%u,\"result\":%u,"
          "\"failure\":%u,\"preview\":{"
          "\"valid\":%s,\"base_generation\":%lu,\"candidate_generation\":%lu,"
          "\"candidate_crc32\":%lu,"
          "\"status\":%u,\"neutral_status\":%u},\"active\":{\"generation\":%lu,"
          "\"neutral_ram\":%s,\"fingerprint\":%lu,\"stored_generation\":%lu},"
          "\"physical_confirmed\":false",
          r.operation_accepted ? "true" : "false", a.runtime_quiesced ? "true" : "false",
          a.automation_requested ? "true" : "false", a.fault_locked ? "true" : "false",
          static_cast<unsigned>(r.status), static_cast<unsigned>(r.result),
          static_cast<unsigned>(r.failure), p.valid_candidate ? "true" : "false",
          static_cast<unsigned long>(p.base_generation),
          static_cast<unsigned long>(p.candidate_generation),
          static_cast<unsigned long>(p.candidate_crc32), static_cast<unsigned>(p.status),
          static_cast<unsigned>(p.neutral_status),
          static_cast<unsigned long>(a.active_ram_generation),
          a.active_is_neutral_ram ? "true" : "false",
          static_cast<unsigned long>(a.active_neutral_fingerprint),
          static_cast<unsigned long>(a.stored_generation));
      if (size <= 0 || static_cast<std::size_t>(size) >= kResponseBytes)
        return ESP_FAIL;
      auto append = [&](const char* format, auto... args) noexcept {
        if (size < 0 || static_cast<std::size_t>(size) >= kResponseBytes)
          return false;
        const int n =
            std::snprintf(scratch_->response + size, kResponseBytes - size, format, args...);
        if (n < 0 || static_cast<std::size_t>(n) >= kResponseBytes - size)
          return false;
        size += n;
        return true;
      };
      const auto& context = a.owner;
      if (!append(",\"owner\":{\"boot_id\":\"%llu\",\"configuration_generation\":\"%llu\","
                  "\"endpoints\":[",
                  static_cast<unsigned long long>(context.boot_id),
                  static_cast<unsigned long long>(context.configuration_generation)))
        return ESP_FAIL;
      if (context.count > context.endpoints.size())
        return ESP_FAIL;
      for (std::size_t i = 0; i < context.count; ++i) {
        const auto& e = context.endpoints[i];
        if (!append("%s{\"endpoint\":%u,\"role\":%u,\"revision\":\"%llu\",\"lifecycle_generation\":"
                    "\"%llu\",\"locator\":%u,\"min_on_ms\":%u,\"min_off_ms\":%u,"
                    "\"manual\":%s,\"requested_on\":%s,\"admitted\":%s}",
                    i ? "," : "", static_cast<unsigned>(e.mode.endpoint),
                    static_cast<unsigned>(e.role), static_cast<unsigned long long>(e.mode.revision),
                    static_cast<unsigned long long>(e.mode.lifecycle_generation),
                    static_cast<unsigned>(e.locator), static_cast<unsigned>(e.min_on_ms),
                    static_cast<unsigned>(e.min_off_ms), e.mode.manual ? "true" : "false",
                    e.mode.requested == output::BinaryOutputState::On ? "true" : "false",
                    e.admitted ? "true" : "false"))
          return ESP_FAIL;
      }
      if (!append("]}}"))
        return ESP_FAIL;
      if (size <= 0 || static_cast<std::size_t>(size) >= kResponseBytes ||
          outputService(this) != service ||
          httpd_resp_set_type(&request, "application/json") != ESP_OK)
        return ESP_FAIL;
      if (r.status != IpoAdminStatus::Handled &&
          httpd_resp_set_status(&request, "409 Conflict") != ESP_OK)
        return ESP_FAIL;
      return httpd_resp_send(&request, scratch_->response, size);
    }
    if (collected == OwnerOutputCollect::Rejected)
      break;
    const auto ticks = pdMS_TO_TICKS(20U);
    vTaskDelay(ticks ? ticks : 1U);
  }
  profile_mailbox_.abandon();
  return fail("503 Service Unavailable");
}

bool EspLocalHttpPanel::hostMatches(httpd_req_t& request) const noexcept {
  char host[32]{};
  const auto len = httpd_req_get_hdr_value_len(&request, "Host");
  if (len == 0U || len >= sizeof(host) ||
      httpd_req_get_hdr_value_str(&request, "Host", host, sizeof(host)) != ESP_OK)
    return false;
  const std::string_view actual(host, len);
  const auto matches = [&](const WifiReadiness& ip) {
    if (!ip.ready)
      return false;
    char expected[24]{};
    const int size = std::snprintf(expected, sizeof(expected), "%u.%u.%u.%u", ip.ipv4[0],
                                   ip.ipv4[1], ip.ipv4[2], ip.ipv4[3]);
    if (size <= 0 || static_cast<std::size_t>(size) >= sizeof(expected))
      return false;
    const std::string_view address(expected, static_cast<std::size_t>(size));
    return actual == address ||
           (actual.size() == address.size() + 3U && actual.substr(0, address.size()) == address &&
            actual.substr(address.size()) == ":80");
  };
  return matches(wifi_.apReadiness()) || matches(wifi_.readiness());
}

bool EspLocalHttpPanel::sameOrigin(httpd_req_t& request) noexcept {
  if (httpd_req_get_hdr_value_len(&request, "Origin") == 0U)
    return true; // Local API clients need no browser headers.
  char host[32]{}, origin[40]{};
  if (httpd_req_get_hdr_value_str(&request, "Host", host, sizeof(host)) != ESP_OK ||
      httpd_req_get_hdr_value_str(&request, "Origin", origin, sizeof(origin)) != ESP_OK)
    return false;
  std::string_view address(host);
  if (address.size() > 3U && address.substr(address.size() - 3U) == ":80")
    address.remove_suffix(3U);
  const std::string_view expected(origin);
  return expected.substr(0, 7U) == "http://" && expected.substr(7U) == address;
}

const NativeAdminAsset* EspLocalHttpPanel::findAsset(std::string_view target) const noexcept {
  if (target == "/")
    target = "/native-admin.html";
  if (!assets_ || count_ > 32U)
    return nullptr;
  for (std::size_t i = 0; i < count_; ++i) {
    const auto& a = assets_[i];
    if (a.target == target && a.data && a.content_type && a.size && a.size <= 256U * 1024U)
      return &a;
  }
  return nullptr;
}

esp_err_t EspLocalHttpPanel::dispatch(httpd_req_t* request) noexcept {
  if (!request || !request->user_ctx ||
      (request->method != HTTP_GET && request->method != HTTP_POST) ||
      (request->method == HTTP_GET && request->content_len != 0U))
    return ESP_FAIL;
  auto& self = *static_cast<EspLocalHttpPanel*>(request->user_ctx);
  const auto admitted = [&] {
    return self.owner_.healthGate().admission([&] { return self.wifi_.listenerReadiness(); });
  };
  const auto service = admitted();
  if (service == 0U || !self.hostMatches(*request) ||
      (request->method == HTTP_POST && !sameOrigin(*request)))
    return ESP_FAIL;
  if (httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK ||
      httpd_resp_set_hdr(request, "Connection", "close") != ESP_OK)
    return ESP_FAIL;
  const std::string_view target(request->uri);
  if (target == "/api/v1/configuration") {
    (void)self.ownerProfileRequest(*request, service);
    return ESP_FAIL;
  }
  if (target == "/api/v1/output/control") {
    (void)self.ownerOutputRequest(*request, service);
    return ESP_FAIL;
  }
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  if (target == "/api/v1/sockets") {
    (void)self.rfSocketRequest(*request, service);
    return ESP_FAIL; // close connection like the existing local routes
  }
#endif
  if (target == "/api/v1/network/scan") {
    if (!self.wifi_.apReadiness().ready || request->content_len != 0U || admitted() != service) {
      (void)httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Network configuration unavailable");
      return ESP_FAIL;
    }
    if (request->method == HTTP_POST) {
      if (self.wifi_.requestLocalScan()) {
        (void)httpd_resp_set_status(request, "202 Accepted");
        (void)httpd_resp_sendstr(request, "Pending");
      } else {
        (void)httpd_resp_set_status(request, "409 Conflict");
        (void)httpd_resp_sendstr(request, "Setup unavailable or busy");
      }
      return ESP_FAIL;
    }
    const auto scan = self.wifi_.localScan();
    char json[2048]{};
    auto offset = std::snprintf(json, sizeof(json), "{\"state\":\"%s\",\"networks\":[",
                                localScanStateName(scan.state));
    if (offset < 0 || static_cast<std::size_t>(offset) >= sizeof(json))
      return ESP_FAIL;
    constexpr char hex[] = "0123456789abcdef";
    for (std::size_t i = 0; i < scan.count && i < scan.networks.size(); ++i) {
      const auto& item = scan.networks[i];
      if (!item.length || item.length > item.ssid.size())
        return ESP_FAIL;
      char name[65]{};
      for (std::size_t j = 0; j < item.length; ++j) {
        name[j * 2U] = hex[item.ssid[j] >> 4U];
        name[j * 2U + 1U] = hex[item.ssid[j] & 15U];
      }
      const auto remaining = sizeof(json) - static_cast<std::size_t>(offset);
      const auto n = std::snprintf(
          json + offset, remaining, "%s{\"ssid_hex\":\"%s\",\"rssi\":%d,\"supported\":%s}",
          i ? "," : "", name, static_cast<int>(item.rssi), item.supported ? "true" : "false");
      if (n < 0 || static_cast<std::size_t>(n) >= remaining)
        return ESP_FAIL;
      offset += n;
    }
    if (static_cast<std::size_t>(offset) + 3U > sizeof(json))
      return ESP_FAIL;
    json[offset++] = ']';
    json[offset++] = '}';
    if (admitted() == service && self.wifi_.apReadiness().ready &&
        httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, json, offset);
    return ESP_FAIL;
  }
  if (request->method == HTTP_POST) {
    char content_type[48]{};
    if (target != "/api/v1/network/config" || !self.wifi_.apReadiness().ready ||
        request->content_len == 0U || request->content_len > 198U ||
        httpd_req_get_hdr_value_str(request, "Content-Type", content_type, sizeof(content_type)) !=
            ESP_OK ||
        std::string_view(content_type) != "application/octet-stream") {
      (void)httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Network configuration unavailable");
      return ESP_FAIL;
    }
    struct PrivateBody {
      std::array<char, 198U> bytes{};
      ~PrivateBody() {
        auto* p = reinterpret_cast<volatile char*>(bytes.data());
        for (std::size_t i = 0; i < bytes.size(); ++i)
          p[i] = 0;
      }
    } body;
    std::size_t offset = 0U;
    while (offset < request->content_len) {
      const auto n =
          httpd_req_recv(request, body.bytes.data() + offset, request->content_len - offset);
      if (n <= 0)
        return ESP_FAIL;
      offset += static_cast<std::size_t>(n);
    }
    const std::string_view payload(body.bytes.data(), offset);
    LocalWifiProfile profile{};
    RuntimeWifiConfig ap_password{};
    const bool ap_change = payload.substr(0, 11U) == "ap_password";
    const bool time_change = payload.substr(0, 13U) == "internet_time";
    bool internet_time = false;
    const bool valid = time_change ? decodeInternetTimeRequest(payload, internet_time)
                       : ap_change ? decodeLocalApPassword(payload, ap_password)
                                   : decodeLocalWifiRequest(payload, profile);
    const bool accepted = valid && admitted() == service && self.wifi_.apReadiness().ready &&
                          (time_change ? self.wifi_.submitInternetTime(internet_time)
                           : ap_change ? self.wifi_.submitLocalApPassword(ap_password)
                                       : self.wifi_.submitLocal(profile));
    clearRuntimeWifiConfig(ap_password);
    clearRuntimeWifiConfig(profile.station);
    if (!valid) {
      (void)httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid Wi-Fi settings");
    } else if (!accepted) {
      (void)httpd_resp_set_status(request, "409 Conflict");
      (void)httpd_resp_sendstr(request, "Setup unavailable or busy");
    } else {
      (void)httpd_resp_set_status(request, "202 Accepted");
      (void)httpd_resp_sendstr(request, "Pending");
    }
    return ESP_FAIL;
  }
  if (target == "/api/v1/network") {
    const auto station = self.wifi_.readiness();
    const auto ap = self.wifi_.apReadiness();
    const auto configured = self.wifi_.configuredMode();
    const auto active =
        ap.ready ? (configured == LocalWifiMode::Ap && !station.ready && !self.wifi_.localBusy()
                        ? LocalWifiMode::Ap
                        : LocalWifiMode::ApSta)
                 : LocalWifiMode::Sta;
    const auto formatIp = [](const WifiReadiness& ip, char* text, std::size_t capacity) {
      if (!ip.ready)
        return std::snprintf(text, capacity, "null");
      return std::snprintf(text, capacity, "\"%u.%u.%u.%u\"", ip.ipv4[0], ip.ipv4[1], ip.ipv4[2],
                           ip.ipv4[3]);
    };
    char sta_ip[24]{}, ap_ip[24]{}, json[384]{};
    (void)formatIp(station, sta_ip, sizeof(sta_ip));
    (void)formatIp(ap, ap_ip, sizeof(ap_ip));
    const bool setup_access = self.wifi_.apReadiness().ready;
    const int size = std::snprintf(
        json, sizeof(json),
        "{\"schema_version\":1,\"configured_mode\":\"%s\","
        "\"active_mode\":\"%s\",\"sta_ip\":%s,"
        "\"ap_ip\":%s,\"configuration_available\":%s,"
        "\"setup_access\":%s,\"ap_protected\":%s,\"internet_time_enabled\":%s,\"operation\":\"%"
        "s\"}",
        localWifiModeName(configured), localWifiModeName(active), sta_ip, ap_ip,
        setup_access && !self.wifi_.localBusy() ? "true" : "false", setup_access ? "true" : "false",
        self.wifi_.apProtected() ? "true" : "false",
        self.wifi_.internetTimeEnabled() ? "true" : "false", self.wifi_.localResult());
    if ((station.ready || ap.ready) && admitted() == service && size > 0 &&
        static_cast<std::size_t>(size) < sizeof(json) &&
        httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, json, size);
  } else if (target == "/api/v1/shelly") {
    const auto wifi = self.wifi_.readiness();
    const auto now = nowMs();
    const auto frame = self.meters_ ? self.meters_->read(now, wifi) : ShellyMeterFrame{};
    char requested[193]{};
    const auto length = httpd_req_get_hdr_value_len(request, "X-BloomML-Shelly-Locators");
    if (length && (length >= sizeof(requested) ||
                   httpd_req_get_hdr_value_str(request, "X-BloomML-Shelly-Locators", requested,
                                               sizeof(requested)) != ESP_OK)) {
      (void)httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid meter lookup");
      return ESP_FAIL;
    }
    const auto size =
        encodeShellyMeters(frame, now, self.scratch_->response, kResponseBytes, requested);
    const auto after = nowMs();
    const auto current = self.wifi_.readiness();
    bool fresh =
        after >= now && current.generation == wifi.generation && current.ready == wifi.ready;
    for (const auto& channel : frame.channels)
      if (channel.status.available &&
          (after < channel.observed_ms || after - channel.observed_ms >= kShellyMeterLifetimeMs))
        fresh = false;
    if (admitted() != service)
      return ESP_FAIL;
    if (!size || !fresh) {
      if (httpd_resp_set_status(request, "503 Service Unavailable") == ESP_OK)
        (void)httpd_resp_sendstr(request, "Meter data unavailable");
    } else if (httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, self.scratch_->response, size);
  } else if (target == "/api/v1/ble/discovery") {
    native::BleDiscoverySnapshot view{};
    const auto size = self.discovery_ && self.discovery_->readDiscovery(view)
                          ? encodeBleDiscovery(view, self.discovery_->scanning(),
                                               self.scratch_->response, kResponseBytes)
                          : 0U;
    if (admitted() != service)
      return ESP_FAIL;
    if (!size) {
      if (httpd_resp_set_status(request, "503 Service Unavailable") == ESP_OK)
        (void)httpd_resp_sendstr(request, "BLE discovery unavailable");
    } else if (httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, self.scratch_->response, size);
  } else if (target == "/api/v1/history/recent") {
    storage::HistoryCursor cursor{};
    char requested[20]{};
    const auto length = httpd_req_get_hdr_value_len(request, "X-BloomML-History-Cursor");
    if (length && (length >= sizeof(requested) ||
                   httpd_req_get_hdr_value_str(request, "X-BloomML-History-Cursor", requested,
                                               sizeof(requested)) != ESP_OK ||
                   !storage::decodeHistoryCursor(requested, cursor))) {
      (void)httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid history cursor");
      return ESP_FAIL;
    }
    const auto page = self.history_ ? self.history_->readHistory(self.scratch_->response,
                                                                 kResponseBytes, nowMs(), cursor)
                                    : storage::HistoryReadResult{};
    if (admitted() != service)
      return ESP_FAIL;
    if (!page.ok) {
      if (httpd_resp_set_status(request, "503 Service Unavailable") == ESP_OK &&
          httpd_resp_set_hdr(request, "Retry-After", "1") == ESP_OK)
        (void)httpd_resp_sendstr(request, "SD history not ready");
    } else {
      char older[32]{};
      if (cursor.selection == storage::HistorySelection::Catalog) {
        if (page.catalog_more)
          (void)std::snprintf(older, sizeof(older), "catalog:%08" PRIx32, page.session);
        else
          (void)std::snprintf(older, sizeof(older), "end");
      } else if (page.older_end > 0L)
        (void)std::snprintf(older, sizeof(older), "%08" PRIx32 ":%ld", page.session,
                            page.older_end);
      else
        (void)std::snprintf(older, sizeof(older), "%s",
                            page.older_end == 0L ? "end" : "unavailable");
      if (httpd_resp_set_hdr(request, "X-BloomML-History-Older", older) == ESP_OK &&
          (!length || httpd_resp_set_hdr(request, "X-BloomML-History-Page", requested) == ESP_OK) &&
          httpd_resp_set_type(request, "application/x-ndjson") == ESP_OK)
        (void)httpd_resp_send(request, self.scratch_->response, page.size);
    }
  } else if (target == "/api/v1/release") {
    const auto* firmware = runtime_config::kFirmwareGitSha;
    if (!isHexIdentity(firmware, 40U))
      firmware = "unavailable";
    const auto size = std::snprintf(
        self.scratch_->response, kResponseBytes,
        "{\"firmware_git_sha\":\"%s\",\"frontend_source_sha256\":\"%s\",\"package_sha256\":\"%s\"}",
        firmware, bloomml_native_admin_source_sha256(), bloomml_native_admin_package_sha256());
    if (admitted() != service)
      return ESP_FAIL;
    if (size > 0 && static_cast<std::size_t>(size) < kResponseBytes &&
        httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, self.scratch_->response, size);
  } else if (target == "/api/v1/status") {
    const auto result = readNativeStatus(self.status_, nowMs, 5000U, self.scratch_->response,
                                         kResponseBytes, self.scratch_->status);
    if (admitted() != service)
      return ESP_FAIL;
    if (result.result != StatusReadResult::Ready) {
      if (httpd_resp_set_status(request, "503 Service Unavailable") == ESP_OK)
        (void)httpd_resp_sendstr(request, "Status unavailable");
    } else if (httpd_resp_set_type(request, "application/json") == ESP_OK)
      (void)httpd_resp_send(request, self.scratch_->response, result.size);
  } else if (const auto* asset = self.findAsset(target)) {
    if (httpd_resp_set_type(request, asset->content_type) != ESP_OK)
      return ESP_FAIL;
    if (asset->content_encoding &&
        httpd_resp_set_hdr(request, "Content-Encoding", asset->content_encoding) != ESP_OK)
      return ESP_FAIL;
    if (admitted() == service) {
      // Large immutable bundles may span several radio scheduling windows.
      // Keep the existing short timeout on APIs and small assets. This socket
      // is closed after the response; do not extend any command deadline.
      if (asset->size >= 64U * 1024U) {
        const int fd = httpd_req_to_sockfd(request);
        const timeval timeout{5, 0};
        if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) != 0)
          ESP_LOGW(kTag, "Static asset send timeout override unavailable");
      }
      const auto started = nowMs();
      const auto rc = httpd_resp_send(request, asset->data, asset->size);
      if (rc != ESP_OK)
        ESP_LOGW(kTag, "Static asset send failed expected_bytes=%u elapsed_ms=%llu rc=%d",
                 static_cast<unsigned>(asset->size),
                 static_cast<unsigned long long>(nowMs() - started), static_cast<int>(rc));
    }
  } else {
    (void)httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "Not found");
  }
  return ESP_FAIL;
}

} // namespace growbox::app::climate_io::runtime::admin
