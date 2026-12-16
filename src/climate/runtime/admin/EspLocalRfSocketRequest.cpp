#include "climate/runtime/admin/EspLocalHttpPanel.h"

#include <cstdio>
#include <esp_timer.h>
#include <freertos/task.h>

namespace growbox::app::climate_io::runtime::admin {
namespace {
std::uint64_t clockMs() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
}
constexpr std::uint64_t kRequestMs = 3000U;

bool sameOrigin(httpd_req_t& request) noexcept {
  char host[32]{}, origin[48]{}, expected[48]{};
  if (httpd_req_get_hdr_value_str(&request, "Host", host, sizeof(host)) != ESP_OK ||
      httpd_req_get_hdr_value_str(&request, "Origin", origin, sizeof(origin)) != ESP_OK)
    return false;
  std::string_view address(host);
  if (address.size() > 3U && address.substr(address.size() - 3U) == ":80")
    address.remove_suffix(3U);
  const int length = std::snprintf(expected, sizeof(expected), "http://%.*s",
                                   static_cast<int>(address.size()), address.data());
  return length > 0 && static_cast<std::size_t>(length) < sizeof(expected) &&
         std::string_view(origin) == expected;
}

esp_err_t failure(httpd_req_t& request, const char* status) noexcept {
  if (httpd_resp_set_status(&request, status) != ESP_OK)
    return ESP_FAIL;
  return httpd_resp_sendstr(&request, "Socket request unavailable");
}
} // namespace

bool EspLocalHttpPanel::bindRfService(LocalRfSocketService& service) noexcept {
  if (task_ || rf_service_ || !service.valid())
    return false;
  rf_service_ = &service;
  return true;
}

std::uint64_t EspLocalHttpPanel::liveService() const noexcept {
  return owner_.healthGate().admission([&] { return wifi_.listenerReadiness(); });
}

std::uint64_t EspLocalHttpPanel::liveRfEpoch() const noexcept {
  const auto service = liveService();
  const auto epoch = rf_admission_.read(service, clockMs());
  return liveService() == service ? epoch : 0U;
}

bool EspLocalHttpPanel::armRfCommand(output::OutputEndpointId endpoint,
                                     output::BinaryOutputState state) noexcept {
  return rf_service_ && rf_service_->canArm() &&
         rf_admission_.arm(endpoint, state, liveService(), clockMs());
}

std::uint64_t EspLocalHttpPanel::preparePhysicalRfApproval(output::OutputMaintenanceControl& owner,
                                                           output::OutputEndpointId endpoint,
                                                           output::BinaryOutputState state,
                                                           bool rf_ready) noexcept {
  const auto service = liveService();
  if (!rf_service_ || !rf_ready || !service || liveRfEpoch() || !owner.valid() ||
      !owner.maintenanceOnly() || owner.transitionActive() ||
      (endpoint != rf433::kRemoteSocket1ClimateEndpoint &&
       endpoint != rf433::kRemoteSocket2ClimateEndpoint &&
       endpoint != rf433::kRemoteSocket3ClimateEndpoint) ||
      (state != output::BinaryOutputState::On && state != output::BinaryOutputState::Off))
    return 0U;
  if (owner.mode() == output::SupervisorMode::BootLocked) {
    if (!owner.requestEnter())
      return 0U;
  } else if (!rf_service_->canArm()) {
    return 0U;
  }
  return liveService() == service ? service : 0U;
}

bool EspLocalHttpPanel::completePhysicalRfApproval(std::uint64_t service,
                                                   output::OutputEndpointId endpoint,
                                                   output::BinaryOutputState state,
                                                   bool rf_ready) noexcept {
  return service && rf_ready && rf_service_ && rf_service_->canArm() && liveService() == service &&
         !liveRfEpoch() && rf_admission_.arm(endpoint, state, service, clockMs());
}

void EspLocalHttpPanel::revokeRfCommand() noexcept {
  rf_admission_.revoke();
}

void EspLocalHttpPanel::beforeMaintenanceTick(bool rf_ready) noexcept {
  if (rf_service_)
    rf_service_->beforeMaintenanceTick(
        clockMs(), [&] { return liveRfEpoch(); }, [&] { return rf_ready; });
}

void EspLocalHttpPanel::afterMaintenanceTick(bool rf_ready) noexcept {
  if (rf_service_)
    rf_service_->afterMaintenanceTick([&] { return liveRfEpoch(); }, [&] { return rf_ready; });
}

// One serialized HTTP task. The only possible write is the exact body
// independently armed from the local service console. No command authority
// is derived from Host, Origin, Wi-Fi, or the remote request itself.
esp_err_t EspLocalHttpPanel::rfSocketRequest(httpd_req_t& request, std::uint64_t service) noexcept {
  if (!rf_service_ || liveService() != service)
    return failure(request, "403 Forbidden");
  const bool post = request.method == HTTP_POST;
  const auto initial_epoch = liveRfEpoch();
  if (!post && initial_epoch == 0U)
    return failure(request, "403 Forbidden");
  auto& mailbox = rf_service_->mailbox();
  (void)mailbox.cancelQueued();
  (void)mailbox.discardDone();
  std::array<char, SocketApi::kBodyBytes> bytes{};
  const auto deadline = clockMs() + kRequestMs;
  if (post) {
    char content_type[32]{};
    if (!sameOrigin(request) || request.content_len == 0U || request.content_len > bytes.size() ||
        httpd_req_get_hdr_value_str(&request, "Content-Type", content_type, sizeof(content_type)) !=
            ESP_OK ||
        std::string_view(content_type) != "application/json")
      return failure(request, "403 Forbidden");
    std::size_t offset = 0U;
    while (offset < request.content_len) {
      if (clockMs() >= deadline || liveService() != service)
        return failure(request, "503 Service Unavailable");
      const auto n = httpd_req_recv(&request, bytes.data() + offset, request.content_len - offset);
      if (n <= 0)
        return ESP_FAIL;
      offset += static_cast<std::size_t>(n);
    }
  }
  const std::string_view body(bytes.data(), post ? request.content_len : 0U);
  const auto now = clockMs();
  if (now >= deadline || liveService() != service)
    return failure(request, "503 Service Unavailable");
  // Consume a bounded, well-formed transport body even for a denied POST.
  // Closing a TCP socket with unread data can reset the response. No grant
  // is consumed or mailbox submitted until initial admission is rechecked.
  if (!initial_epoch || liveRfEpoch() != initial_epoch)
    return failure(request, "403 Forbidden");
  const auto epoch = post ? rf_admission_.reserve(body, service, now) : liveRfEpoch();
  if (!epoch || epoch != initial_epoch || liveRfEpoch() != epoch)
    return failure(request, "403 Forbidden");
  if (!mailbox.submit(post, body, epoch, now, deadline))
    return failure(request, "409 Conflict");
  for (;;) {
    const auto current = clockMs();
    const auto live = liveRfEpoch();
    SocketApiResult result{};
    const auto state = mailbox.collect(live, current, scratch_->response, kResponseBytes, result);
    if (state == SocketHttpResult::Ready && live == epoch && liveRfEpoch() == epoch) {
      if (result == SocketApiResult::Ok || result == SocketApiResult::Accepted) {
        if (!rf_admission_.appendProjection(scratch_->response, kResponseBytes, service, clockMs(),
                                            epoch) ||
            liveRfEpoch() != epoch)
          return failure(request, "503 Service Unavailable");
        if (httpd_resp_set_status(
                &request, result == SocketApiResult::Ok ? "200 OK" : "202 Accepted") != ESP_OK ||
            httpd_resp_set_type(&request, "application/json") != ESP_OK)
          return ESP_FAIL;
        return httpd_resp_sendstr(&request, scratch_->response);
      }
      return failure(request,
                     result == SocketApiResult::Invalid ? "400 Bad Request"
                     : result == SocketApiResult::Busy || result == SocketApiResult::NotReady
                         ? "409 Conflict"
                         : "503 Service Unavailable");
    }
    if (state != SocketHttpResult::Pending || live != epoch || current >= deadline) {
      (void)mailbox.cancelQueued();
      (void)mailbox.discardDone();
      return failure(request, "503 Service Unavailable");
    }
    const auto ticks = pdMS_TO_TICKS(20U);
    vTaskDelay(ticks ? ticks : 1U);
  }
}

} // namespace growbox::app::climate_io::runtime::admin
