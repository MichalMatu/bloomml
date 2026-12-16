#pragma once

#include "climate/runtime/profile/IpoProfileActivationTransaction.h"

#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class IpoAdminOperation : std::uint8_t {
  Status = 0,
  Quiesce = 4,
  Resume = 5,
  EnrollShelly = 9,
  ActivateAndSave = 10,
  ReadSaved = 11
};
enum class IpoAdminStatus : std::uint8_t { Denied, InvalidRequest, Handled = 3 };

struct LocalRequestWindow {
  std::uint64_t now_ms{};
  std::uint64_t service{};
};

struct IpoAdminRequest {
  IpoAdminOperation operation{IpoAdminOperation::Status};
  std::string_view body{};
  std::uint32_t base_generation{};
  std::uint64_t service{};
  std::uint64_t deadline_ms{};
};

struct IpoAdminResponse {
  IpoAdminStatus status{IpoAdminStatus::Denied};
  bool operation_accepted{false};
  profile::IpoProfileReadback readback{};
  profile::IpoActivationResult result{profile::IpoActivationResult::Idle};
  profile::IpoActivationResult failure{profile::IpoActivationResult::Idle};
};

// The HTTP mailbox dispatches here on the serialized profile owner. The
// activation gate and transaction retain the safety and rollback decisions.
class IpoAdminApi final {
public:
  using ReadObservation = LocalRequestWindow (*)(const void*) noexcept;
  IpoAdminApi(profile::IpoProfileActivationTransaction& transaction, ReadObservation read,
              const void* context) noexcept
      : transaction_(transaction), read_(read), context_(context) {}

  IpoAdminResponse handle(const IpoAdminRequest& request,
                          profile::EncodedIpoProfile* saved = nullptr) noexcept {
    const Admission admission{*this, request};
    if (!isAdmitted(&admission))
      return {};
    if (!validRequest(request))
      return {IpoAdminStatus::InvalidRequest};
    IpoAdminResponse response{};
    switch (request.operation) {
    case IpoAdminOperation::Status:
      break;
    case IpoAdminOperation::ReadSaved:
      response.operation_accepted = saved && transaction_.readStoredNeutral(*saved);
      break;
    case IpoAdminOperation::ActivateAndSave: {
      if (!transaction_.currentConfigurationWritable()) {
        response.result = profile::IpoActivationResult::StorageFailed;
        response.status = IpoAdminStatus::Handled;
        response.readback = transaction_.readback();
        return response;
      }
      if (request.base_generation != transaction_.readback().stored_generation) {
        response.result = profile::IpoActivationResult::GenerationConflict;
        response.status = IpoAdminStatus::Handled;
        response.readback = transaction_.readback();
        return response;
      }
      response.operation_accepted =
          transaction_.applyAndSave(request.body.data(), request.body.size(),
                                    request.base_generation, isAdmitted,
                                    &admission) == profile::IpoActivationResult::SavedVerified;
      break;
    }
    case IpoAdminOperation::EnrollShelly:
      response.operation_accepted = transaction_.configureShellyIdentity(request.body);
      break;
    case IpoAdminOperation::Quiesce:
    case IpoAdminOperation::Resume:
      response.operation_accepted =
          transaction_.requestQuiesce(request.operation == IpoAdminOperation::Quiesce);
      break;
    default:
      return {IpoAdminStatus::InvalidRequest};
    }
    if (!isAdmitted(&admission))
      return {};
    response.status = IpoAdminStatus::Handled;
    response.result = transaction_.lastResult();
    response.failure = transaction_.lastFailure();
    response.readback = transaction_.readback();
    return response;
  }

private:
  struct Admission {
    const IpoAdminApi& api;
    const IpoAdminRequest& request;
  };
  static bool isAdmitted(const void* context) noexcept {
    const auto& admission = *static_cast<const Admission*>(context);
    const auto& api = admission.api;
    const auto& request = admission.request;
    if (!api.read_ || !request.service)
      return false;
    const auto live = api.read_(api.context_);
    return live.service == request.service && live.now_ms < request.deadline_ms;
  }
  static bool validRequest(const IpoAdminRequest& request) noexcept {
    if (request.operation == IpoAdminOperation::ActivateAndSave)
      return !request.body.empty() && request.body.size() <= profile::kMaximumIpoProfileJsonBytes;
    if (request.operation == IpoAdminOperation::EnrollShelly)
      return request.body.size() >= 16U && request.body.size() <= 24U && !request.base_generation;
    if (!request.body.empty())
      return false;
    return request.base_generation == 0U;
  }
  profile::IpoProfileActivationTransaction& transaction_;
  ReadObservation read_;
  const void* context_;
};

} // namespace growbox::app::climate_io::runtime::admin
