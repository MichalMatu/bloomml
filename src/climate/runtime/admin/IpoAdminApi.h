#pragma once

#include "climate/runtime/admin/LocalSessionOwner.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"

#include <string_view>

namespace growbox::app::climate_io::runtime::admin {

enum class IpoAdminOperation : std::uint8_t {
  Status,
  Preview,
  Activate,
  DiscardPreview,
  Quiesce,
  Resume,
  SaveActive,
  PreviewStored,
  ObserveShelly,
  EnrollShelly
};
enum class IpoAdminStatus : std::uint8_t { Denied, InvalidRequest, PreviewRequired, Handled };

struct IpoAdminRequest {
  IpoAdminOperation operation{IpoAdminOperation::Status};
  std::string_view body{};
  std::uint32_t base_generation{};
  std::uint32_t candidate_crc32{};
  std::uint64_t service{};
  std::uint64_t epoch{};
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

// Serialized profile owner, outside the 1 s control loop. Only the
// existing authenticated transport may supply a verified session epoch.
// This is NOT a listener, and is not wired into the local HTTP panel.
// The activation gate remains authoritative; discard only cancels preview,
// while transaction failures use the existing verified RAM/NVS rollback.
class IpoAdminApi final {
public:
  using ReadObservation = LoginObservation (*)(const void*) noexcept;
  IpoAdminApi(profile::IpoProfileActivationTransaction& transaction,
              const SessionAdmissionMailbox& sessions, ReadObservation read,
              const void* context) noexcept
      : transaction_(transaction), sessions_(sessions), read_(read), context_(context) {}

  IpoAdminResponse handle(const IpoAdminRequest& request) noexcept {
    const Admission admission{*this, request};
    if (!isAdmitted(&admission))
      return {};
    if (!validRequest(request))
      return {IpoAdminStatus::InvalidRequest};
    if (request.operation != IpoAdminOperation::Status)
      transaction_.cancelStoredBootRestore();
    // A replacement session must never inherit a prepared token, even
    // when the candidate CRC and base generation are exactly the same.
    if (preview_epoch_ != 0U &&
        (preview_epoch_ != request.epoch || preview_service_ != request.service)) {
      transaction_.forgetPreview();
      preview_epoch_ = preview_service_ = 0U;
    }
    IpoAdminResponse response{};
    switch (request.operation) {
    case IpoAdminOperation::Status:
      break;
    case IpoAdminOperation::Preview:
      discard();
      response.preview = transaction_.preview(request.body.data(), request.body.size());
      if (response.preview.valid_candidate) {
        preview_epoch_ = request.epoch;
        preview_service_ = request.service;
      }
      break;
    case IpoAdminOperation::Activate:
      if (!preview_epoch_)
        return {IpoAdminStatus::PreviewRequired};
      (void)transaction_.activate(request.base_generation, request.candidate_crc32, isAdmitted,
                                  &admission);
      // One activation attempt per authorized preview. The transaction
      // performs rollback itself; do not erase its result on completion.
      transaction_.forgetPreview();
      preview_epoch_ = preview_service_ = 0U;
      break;
    case IpoAdminOperation::DiscardPreview:
      discard();
      break;
    case IpoAdminOperation::SaveActive:
      discard();
      (void)transaction_.saveActiveNeutral(isAdmitted, &admission);
      break;
    case IpoAdminOperation::PreviewStored:
      discard();
      response.preview = transaction_.previewStoredNeutral();
      if (response.preview.valid_candidate) {
        preview_epoch_ = request.epoch;
        preview_service_ = request.service;
      }
      break;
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
      preview_epoch_ = preview_service_ = 0U;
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
    if (!api.read_ || !request.service || !request.epoch)
      return false;
    const auto live = api.read_(api.context_);
    return live.admission == request.service && live.now_ms < request.deadline_ms &&
           api.sessions_.read(live.admission, live.now_ms) == request.epoch;
  }
  static bool validRequest(const IpoAdminRequest& request) noexcept {
    if (request.operation == IpoAdminOperation::Preview)
      return !request.body.empty() && request.body.size() <= profile::kMaximumIpoProfileJsonBytes &&
             request.base_generation == 0U && request.candidate_crc32 == 0U;
    if (request.operation == IpoAdminOperation::ObserveShelly ||
        request.operation == IpoAdminOperation::EnrollShelly)
      return request.body.size() == 24U && !request.base_generation && !request.candidate_crc32;
    if (!request.body.empty())
      return false;
    return request.operation == IpoAdminOperation::Activate ||
           (request.base_generation == 0U && request.candidate_crc32 == 0U);
  }
  void discard() noexcept {
    transaction_.cancelPreview();
    preview_epoch_ = preview_service_ = 0U;
  }

  profile::IpoProfileActivationTransaction& transaction_;
  const SessionAdmissionMailbox& sessions_;
  ReadObservation read_;
  const void* context_;
  std::uint64_t preview_epoch_{};
  std::uint64_t preview_service_{};
};

} // namespace growbox::app::climate_io::runtime::admin
