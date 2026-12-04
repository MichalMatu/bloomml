#include "climate/runtime/admin/SocketApi.h"

#include <algorithm>
#include <cJSON.h>
#include <cstring>
#include <limits>
#include <memory>

namespace growbox::app::climate_io::runtime::admin {
namespace {
using Physical = output::PhysicalOutputState;
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

bool validId(std::string_view id) noexcept {
  return !id.empty() && id.size() <= SocketApi::kTextBytes &&
         std::all_of(id.begin(), id.end(), [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
         });
}

bool validName(std::string_view name) noexcept {
  // Bounded UTF-8 bytes; no ASCII control characters or embedded NUL.
  return name.size() <= SocketApi::kTextBytes &&
         std::all_of(name.begin(), name.end(),
                     [](unsigned char c) { return c >= 32U && c != 127U; });
}

template <std::size_t N> void copyText(std::array<char, N>& out, std::string_view value) noexcept {
  out.fill('\0');
  std::copy(value.begin(), value.end(), out.begin());
}

bool validState(Physical state) noexcept {
  return state == Physical::Unknown || state == Physical::On || state == Physical::Off;
}

bool addState(cJSON* object, const char* key, Physical state) noexcept {
  if (state == Physical::Unknown)
    return cJSON_AddNullToObject(object, key) != nullptr;
  return cJSON_AddStringToObject(object, key, state == Physical::On ? "on" : "off") != nullptr;
}

const char* operationName(SocketOperation operation) noexcept {
  switch (operation) {
  case SocketOperation::Pending:
    return "pending";
  case SocketOperation::Completed:
    return "completed";
  case SocketOperation::Failed:
    return "failed";
  default:
    return "idle";
  }
}

const char* field(const cJSON* object, const char* key) noexcept {
  const auto* value = cJSON_GetObjectItemCaseSensitive(object, key);
  return cJSON_IsString(value) ? value->valuestring : nullptr;
}

bool exactFields(const cJSON* object, const char* third) noexcept {
  if (!cJSON_IsObject(object) || cJSON_GetArraySize(object) != 3)
    return false;
  unsigned mask = 0U;
  const cJSON* item = nullptr;
  cJSON_ArrayForEach(item, object) {
    if (!item->string)
      return false;
    const unsigned bit = std::strcmp(item->string, "id") == 0       ? 1U
                         : std::strcmp(item->string, "action") == 0 ? 2U
                         : std::strcmp(item->string, third) == 0    ? 4U
                                                                    : 0U;
    if (bit == 0U || (mask & bit) != 0U)
      return false;
    mask |= bit;
  }
  return mask == 7U;
}

Json parseBody(std::string_view body) noexcept {
  Json result(nullptr, &cJSON_Delete);
  if (body.empty() || body.size() > SocketApi::kBodyBytes ||
      body.find('\0') != std::string_view::npos || body.find("\\u0000") != std::string_view::npos)
    return result;
  const char* end = nullptr;
  result.reset(cJSON_ParseWithLengthOpts(body.data(), body.size(), &end, 0));
  if (!result || !end)
    return Json(nullptr, &cJSON_Delete);
  while (end < body.data() + body.size() &&
         (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
    ++end;
  if (end != body.data() + body.size())
    result.reset();
  return result;
}
} // namespace

SocketApi::Entry* SocketApi::find(output::OutputEndpointId endpoint) noexcept {
  for (std::size_t i = 0U; i < count_; ++i)
    if (entries_[i].endpoint == endpoint)
      return &entries_[i];
  return nullptr;
}

SocketApi::Entry* SocketApi::find(std::string_view id) noexcept {
  for (std::size_t i = 0U; i < count_; ++i)
    if (id == entries_[i].id.data())
      return &entries_[i];
  return nullptr;
}

bool SocketApi::add(output::OutputEndpointId endpoint, std::string_view id,
                    SocketTransport transport, std::string_view name) noexcept {
  if (busy_ || count_ == entries_.size() || !output::isValidOutputEndpoint(endpoint) ||
      !validId(id) || !validName(name) || find(endpoint) || find(id) ||
      (transport != SocketTransport::Shelly && transport != SocketTransport::Rf433))
    return false;
  auto& entry = entries_[count_++];
  entry.endpoint = endpoint;
  entry.transport = transport;
  copyText(entry.id, id);
  copyText(entry.name, name);
  return true;
}

bool SocketApi::setReady(output::OutputEndpointId endpoint, bool ready) noexcept {
  auto* entry = find(endpoint);
  if (!entry)
    return false;
  entry->ready = ready;
  if (!ready) {
    entry->relay = Physical::Unknown;
    if (busy_ && pending_.endpoint == endpoint) {
      if (taken_) {
        // The owner must drain a dispatched request, even after readiness recovers.
        pending_revoked_ = true;
      } else {
        entry->operation = SocketOperation::Failed;
        busy_ = false;
        pending_ = {};
      }
    }
  }
  return true;
}

void SocketApi::revokeAll() noexcept {
  refreshReadiness([](auto, auto) { return false; });
}

bool SocketApi::reportRelay(output::OutputEndpointId endpoint, Physical state) noexcept {
  auto* entry = find(endpoint);
  if (!entry || entry->transport != SocketTransport::Shelly || !validState(state) ||
      (!entry->ready && state != Physical::Unknown))
    return false;
  entry->relay = state;
  return true;
}

bool SocketApi::take(SocketRequest& request) noexcept {
  request = {};
  if (!busy_ || taken_)
    return false;
  taken_ = true;
  request = pending_;
  return true;
}

bool SocketApi::authorized(const SocketRequest& request) const noexcept {
  return busy_ && taken_ && !pending_revoked_ && request.sequence == pending_.sequence &&
         request.endpoint == pending_.endpoint && request.state == pending_.state &&
         request.transport == pending_.transport;
}

bool SocketApi::complete(const SocketRequest& request, bool success, Physical relay,
                         SocketSignal signal) noexcept {
  if (!busy_ || !taken_ || request.sequence != pending_.sequence ||
      request.endpoint != pending_.endpoint || request.state != pending_.state ||
      request.transport != pending_.transport)
    return false;
  auto* entry = find(request.endpoint);
  const auto expected =
      request.state == output::BinaryOutputState::On ? Physical::On : Physical::Off;
  success = success && entry->ready && !pending_revoked_;
  if (entry->transport == SocketTransport::Shelly)
    success = success && relay == expected && signal == SocketSignal::None;
  else
    success = success && relay == Physical::Unknown &&
              (signal == SocketSignal::Sent || signal == SocketSignal::Observed);
  entry->operation = success ? SocketOperation::Completed : SocketOperation::Failed;
  entry->relay = success && entry->transport == SocketTransport::Shelly ? relay : Physical::Unknown;
  entry->signal =
      success && entry->transport == SocketTransport::Rf433 ? signal : SocketSignal::None;
  if (success)
    entry->last = expected;
  busy_ = false;
  taken_ = false;
  pending_revoked_ = false;
  pending_ = {};
  return true;
}

std::size_t SocketApi::encode(char* response, std::size_t capacity) const noexcept {
  if (!response || capacity == 0U)
    return 0U;
  response[0] = '\0';
  if (capacity > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    return 0U;
  Json root(cJSON_CreateObject(), &cJSON_Delete);
  auto* list = root ? cJSON_AddArrayToObject(root.get(), "sockets") : nullptr;
  if (!list)
    return 0U;
  for (std::size_t i = 0U; i < count_; ++i) {
    const auto& entry = entries_[i];
    auto* value = cJSON_CreateObject();
    if (!value)
      return 0U;
    if (!cJSON_AddItemToArray(list, value)) {
      cJSON_Delete(value);
      return 0U;
    }
    const auto* signal = entry.signal == SocketSignal::Observed ? "observed" : "sent";
    if (!cJSON_AddStringToObject(value, "id", entry.id.data()) ||
        !cJSON_AddStringToObject(value, "name", entry.name.data()) ||
        !cJSON_AddStringToObject(value, "transport",
                                 entry.transport == SocketTransport::Shelly ? "shelly" : "rf433") ||
        !cJSON_AddBoolToObject(value, "switch_ready", entry.ready && !busy_) ||
        !addState(value, "reported_state", entry.relay) ||
        !addState(value, "last_command", entry.last) ||
        !(entry.signal == SocketSignal::None ? cJSON_AddNullToObject(value, "signal")
                                             : cJSON_AddStringToObject(value, "signal", signal)) ||
        !cJSON_AddStringToObject(value, "operation", operationName(entry.operation)))
      return 0U;
  }
  if (!cJSON_PrintPreallocated(root.get(), response, static_cast<int>(capacity), 0)) {
    response[0] = '\0';
    return 0U;
  }
  return std::strlen(response);
}

SocketApiResult SocketApi::handle(std::string_view method, std::string_view body, char* response,
                                  std::size_t capacity) noexcept {
  if (!response || capacity < kResponseBytes)
    return SocketApiResult::EncodingFailed;
  response[0] = '\0';
  if (method == "GET" && body.empty()) {
    if (!encode(response, capacity))
      return SocketApiResult::EncodingFailed;
    refresh_requested_ = true;
    return SocketApiResult::Ok;
  }
  if (method != "POST")
    return SocketApiResult::Invalid;
  auto json = parseBody(body);
  const auto* id = json ? field(json.get(), "id") : nullptr;
  const auto* action = json ? field(json.get(), "action") : nullptr;
  auto* entry = id ? find(id) : nullptr;
  if (!entry || !action)
    return SocketApiResult::Invalid;
  if (busy_)
    return SocketApiResult::Busy;
  const auto previous = *entry;
  SocketApiResult result = SocketApiResult::Ok;
  if (std::strcmp(action, "rename") == 0 && exactFields(json.get(), "name")) {
    const auto* name = field(json.get(), "name");
    if (!name || !*name || !validName(name))
      return SocketApiResult::Invalid;
    copyText(entry->name, name);
  } else if (std::strcmp(action, "set") == 0 && exactFields(json.get(), "state")) {
    const auto* state = field(json.get(), "state");
    if (!state || (std::strcmp(state, "on") != 0 && std::strcmp(state, "off") != 0))
      return SocketApiResult::Invalid;
    if (!entry->ready || sequence_ == std::numeric_limits<std::uint64_t>::max())
      return SocketApiResult::NotReady;
    pending_ = {++sequence_, entry->endpoint,
                std::strcmp(state, "on") == 0 ? output::BinaryOutputState::On
                                              : output::BinaryOutputState::Off,
                entry->transport};
    busy_ = true;
    taken_ = false;
    pending_revoked_ = false;
    entry->operation = SocketOperation::Pending;
    entry->relay = Physical::Unknown;
    entry->signal = SocketSignal::None;
    result = SocketApiResult::Accepted;
  } else {
    return SocketApiResult::Invalid;
  }
  if (encode(response, capacity))
    return result;
  *entry = previous;
  busy_ = false;
  taken_ = false;
  pending_ = {};
  return SocketApiResult::EncodingFailed;
}

} // namespace growbox::app::climate_io::runtime::admin
