#pragma once

#include "climate/runtime/profile/IpoProfileActivationTransaction.h"

#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class IpoAdminOperation : std::uint8_t {
  Status = 0,
  Preview = 1,
  Quiesce = 4,
  Resume = 5,
  ObserveShelly = 8,
  EnrollShelly = 9,
  ActivateAndSave = 10,
  ReadSaved = 11
};
enum class IpoAdminStatus : std::uint8_t { Denied, InvalidRequest, PreviewRequired, Handled };

struct LocalRequestWindow {
  std::uint64_t now_ms{};
  std::uint64_t service{};
};

struct IpoAdminRequest {
  IpoAdminOperation operation{IpoAdminOperation::Status};
  std::string_view body{};
  std::uint32_t base_generation{};
  std::uint32_t candidate_crc32{};
  std::uint64_t service{};
  std::uint64_t deadline_ms{};
};

struct IpoAdminResponse {
  IpoAdminStatus status{IpoAdminStatus::Denied};
  bool operation_accepted{false};
  profile::IpoStagePreview preview{};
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
    if (preview_service_ != 0U && preview_service_ != request.service)
      discard();
    IpoAdminResponse response{};
    switch (request.operation) {
    case IpoAdminOperation::Status:
      break;
    case IpoAdminOperation::ReadSaved:
      response.operation_accepted = saved && transaction_.readStoredNeutral(*saved);
      break;
    case IpoAdminOperation::Preview:
      if (!transaction_.currentConfigurationWritable()) {
        discard();
        response.status = IpoAdminStatus::Handled;
        response.result = profile::IpoActivationResult::StorageFailed;
        return response;
      }
      if (request.base_generation != transaction_.readback().stored_generation) {
        response.status = IpoAdminStatus::Handled;
        response.result = profile::IpoActivationResult::GenerationConflict;
        return response;
      }
      transaction_.cancelStoredBootRestore();
      discard();
      response.preview = transaction_.preview(request.body.data(), request.body.size());
      if (response.preview.valid_candidate) {
        preview_service_ = request.service;
        resume_after_save_ = transaction_.readback().automation_requested;
      }
      break;
    case IpoAdminOperation::ActivateAndSave: {
      if (!transaction_.currentConfigurationWritable()) {
        discard();
        response.status = IpoAdminStatus::Handled;
        response.result = profile::IpoActivationResult::StorageFailed;
        return response;
      }
      if (!preview_service_)
        return {IpoAdminStatus::PreviewRequired};
      const auto applied = transaction_.activate(request.base_generation, request.candidate_crc32,
                                                 isAdmitted, &admission);
      if (applied == profile::IpoActivationResult::AppliedVerified) {
        response.operation_accepted = true;
        if (transaction_.saveActiveNeutral(isAdmitted, &admission) !=
            profile::IpoActivationResult::SavedVerified)
          (void)transaction_.requestQuiesce(true);
        else if (resume_after_save_ && isAdmitted(&admission))
          (void)transaction_.requestQuiesce(false);
      }
      // One activation attempt per preview. The transaction
      // performs rollback itself; do not erase its result on completion.
      transaction_.forgetPreview();
      preview_service_ = 0U;
      break;
    }
    case IpoAdminOperation::ObserveShelly:
    case IpoAdminOperation::EnrollShelly:
      response.operation_accepted = transaction_.configureShellyIdentity(
          request.body, request.operation == IpoAdminOperation::EnrollShelly);
      break;
    case IpoAdminOperation::Quiesce:
    case IpoAdminOperation::Resume:
      response.operation_accepted =
          transaction_.requestQuiesce(request.operation == IpoAdminOperation::Quiesce);
      break;
    default:
      return {IpoAdminStatus::InvalidRequest};
    }
    if (!isAdmitted(&admission)) {
      transaction_.forgetPreview();
      preview_service_ = 0U;
      return {};
    }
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
    if (request.operation == IpoAdminOperation::Preview)
      return !request.body.empty() && request.body.size() <= profile::kMaximumIpoProfileJsonBytes &&
             request.candidate_crc32 == 0U;
    if (request.operation == IpoAdminOperation::ObserveShelly ||
        request.operation == IpoAdminOperation::EnrollShelly)
      return request.body.size() >= 16U && request.body.size() <= 24U && !request.base_generation &&
             !request.candidate_crc32;
    if (!request.body.empty())
      return false;
    return request.operation == IpoAdminOperation::ActivateAndSave ||
           (request.base_generation == 0U && request.candidate_crc32 == 0U);
  }
  void discard() noexcept {
    transaction_.cancelPreview();
    preview_service_ = 0U;
    resume_after_save_ = false;
  }

  profile::IpoProfileActivationTransaction& transaction_;
  ReadObservation read_;
  const void* context_;
  std::uint64_t preview_service_{};
  bool resume_after_save_{};
};

} // namespace growbox::app::climate_io::runtime::admin
