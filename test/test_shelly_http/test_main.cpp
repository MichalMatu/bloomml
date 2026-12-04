#include "climate/runtime/network/ShellyReadOnlyHttp.h"
#include <esp_http_client.h>

#include <cassert>
#include <cstring>
#include <string>

namespace o = growbox::app::output;
namespace r = growbox::app::climate_io::runtime;
namespace {
esp_http_client_config_t current{};
std::string body;
std::string posted;
std::string expected_url = "http://192.168.10.20/rpc";
unsigned opens = 0, closes = 0;
int status = 200;
bool complete = true;
bool init_ok = true, setup_ok = true, perform_ok = true, cleanup_ok = true;
} // namespace
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* c) {
  ++opens;
  assert(c && std::strcmp(c->url, expected_url.c_str()) == 0);
  assert(c->method == HTTP_METHOD_POST && c->disable_auto_redirect);
  assert(c->timeout_ms == 1000 && c->max_authorization_retries == -1 && !c->keep_alive_enable);
  current = *c;
  return init_ok ? &current : nullptr;
}
esp_err_t esp_http_client_set_header(esp_http_client_handle_t, const char*, const char*) {
  return setup_ok ? ESP_OK : ESP_FAIL;
}
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t, const char* data, int n) {
  posted.assign(data, static_cast<std::size_t>(n));
  return ESP_OK;
}
esp_err_t esp_http_client_perform(esp_http_client_handle_t) {
  if (!perform_ok)
    return ESP_FAIL;
  // Deliver in two chunks, as the real HTTP client may.
  auto n = body.size() / 2;
  esp_http_client_event_t e{HTTP_EVENT_ON_DATA, current.user_data, body.data(),
                            static_cast<int>(n)};
  if (current.event_handler(&e) != ESP_OK)
    return ESP_FAIL;
  e.data = body.data() + n;
  e.data_len = static_cast<int>(body.size() - n);
  return current.event_handler(&e);
}
int esp_http_client_get_status_code(esp_http_client_handle_t) {
  return status;
}
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t) {
  return complete;
}
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t) {
  ++closes;
  return cleanup_ok ? ESP_OK : ESP_FAIL;
}

int main() {
  r::ShellyReadOnlyLocation loc{{192, 168, 10, 20}, {{2, 2, 3, 4, 5, 6}, 4, 3, false}};
  r::ShellyReadOnlyHttp client(loc);
  o::ShellyRpcRequest req{17, o::ShellyRpcMethod::GetStatus, loc.channel, false};
  o::ShellyRpcResponse response{};
  body =
      R"({"id":17,"src":"shellypstripg4-020203040506","result":{"id":3,"output":true,"apower":2.5}})";
  assert(client.exchange(req, response) && response.status.output);
  assert(posted == R"({"id":17,"method":"Switch.GetStatus","params":{"id":3}})");
  req.target.actuator = true;
  req.method = o::ShellyRpcMethod::Set;
  assert(!client.exchange(req, response) && !response.ok && opens == 1);
  req.method = o::ShellyRpcMethod::GetStatus;
  req.target.component = 2;
  assert(!client.exchange(req, response) && opens == 1);
  req.target.component = 3;
  status = 302;
  assert(!client.exchange(req, response) && !response.ok);
  status = 200;
  complete = false;
  assert(!client.exchange(req, response));
  complete = true;
  body.assign(o::kShellyRpcMaxBody + 1, 'x');
  assert(!client.exchange(req, response));
  loc.ipv4 = {8, 8, 8, 8};
  r::ShellyReadOnlyHttp public_client(loc);
  assert(!public_client.exchange(req, response));
  assert(opens == 4 && closes == opens);

  using Result = r::ShellyReadOnlyHttpResult;
  const auto valid_body =
      R"({"id":17,"src":"shellypstripg4-020203040506","result":{"id":3,"output":true,"apower":2.5}})";
  body = valid_body;
  auto diagnose = [&] { return client.exchangeDetailed(req, response); };
  assert(diagnose() == Result::Ok && response.ok);
  init_ok = false;
  assert(diagnose() == Result::ClientInitFailed && !response.ok);
  init_ok = true;
  setup_ok = false;
  assert(diagnose() == Result::RequestSetupFailed && !response.ok);
  setup_ok = true;
  perform_ok = false;
  assert(diagnose() == Result::TransportFailed && !response.ok);
  perform_ok = true;
  status = 401;
  assert(diagnose() == Result::HttpUnauthorized && !response.ok);
  status = 403;
  assert(diagnose() == Result::HttpUnauthorized && !response.ok);
  status = 302;
  assert(diagnose() == Result::HttpRejected && !response.ok);
  status = 200;
  complete = false;
  assert(diagnose() == Result::IncompleteBody && !response.ok);
  complete = true;
  body.assign(o::kShellyRpcMaxBody + 1U, 'x');
  assert(diagnose() == Result::BodyOverflow && !response.ok);
  body = "{}";
  assert(diagnose() == Result::InvalidRpcReply && !response.ok);
  body = valid_body;
  cleanup_ok = false;
  assert(diagnose() == Result::CleanupFailed && !response.ok);
  cleanup_ok = true;
  req.method = o::ShellyRpcMethod::Set;
  assert(diagnose() == Result::InvalidRequest && !response.ok);
  assert(opens == closes + 1U);

  loc.ipv4 = {192, 168, 10, 20};
  r::ShellyReadOnlyTargets targets = r::ShellyReadOnlyTargets::single(loc);
  targets.count = 2U;
  targets.locations[1] = loc;
  targets.locations[1].ipv4[3] = 21U;
  targets.locations[1].channel.mac[5] = 7U;
  targets.locations[1].channel.component = 0U;
  targets.locations[1].channel.generation = 3U;
  assert(targets.valid());
  r::ShellyReadOnlyHttp shared(targets);
  req.method = o::ShellyRpcMethod::GetStatus;
  req.target = loc.channel;
  body = valid_body;
  assert(shared.exchange(req, response));
  expected_url = "http://192.168.10.21/rpc";
  req.target = targets.locations[1].channel;
  body = R"({"id":17,"src":"shellyplugsg3-020203040507","result":{"id":0,"output":false}})";
  assert(shared.exchange(req, response) && !response.status.output);
  const auto before_unknown = opens;
  req.target.mac[5] = 99U;
  assert(shared.exchangeDetailed(req, response) == Result::InvalidRequest);
  assert(opens == before_unknown);

  loc.channel.actuator = true;
  expected_url = "http://192.168.10.20/rpc";
  r::ShellyReadOnlyHttp maintenance(r::ShellyReadOnlyTargets::single(loc),
                                    r::ShellyRpcAccess::Maintenance);
  req.target = loc.channel;
  req.method = o::ShellyRpcMethod::Set;
  req.on = true;
  body = R"({"id":17,"src":"shellypstripg4-020203040506","result":{"was_on":false}})";
  assert(maintenance.exchange(req, response));
  assert(posted == R"({"id":17,"method":"Switch.Set","params":{"id":3,"on":true}})");
  req.target.actuator = false;
  assert(!maintenance.exchange(req, response));
  req.target.actuator = true;
  loc.channel.actuator = false;
  r::ShellyReadOnlyHttp meter(r::ShellyReadOnlyTargets::single(loc),
                              r::ShellyRpcAccess::Maintenance);
  assert(!meter.exchange(req, response));
}
