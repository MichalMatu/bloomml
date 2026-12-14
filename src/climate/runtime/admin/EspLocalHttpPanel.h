#pragma once

#include "climate/input/ble/BleClimateScanner.h"
#include "climate/runtime/admin/LocalOwnerProofService.h"
#include "climate/runtime/admin/NativeAdminAssets.h"
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
#include "climate/runtime/admin/LocalRfCommandAdmission.h"
#include "climate/runtime/admin/LocalRfSocketService.h"
#endif
#include "climate/runtime/admin/NativeStatusRead.h"
#include "climate/runtime/admin/ServerOwner.h"
#include "climate/runtime/admin/ShellyMeterSnapshot.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#include "climate/storage/Stage27TelemetryLogger.h"

#include <array>
#include <esp_http_server.h>
#include <optional>

namespace growbox::app::climate_io::runtime::admin {

// Local read-only panel. One server lifecycle, one existing cycle snapshot.
// No login, credential ingress, output requests or network I/O on the control tick.
class EspLocalHttpPanel final {
public:
  EspLocalHttpPanel(RuntimeWifiProvisioningTask& wifi, const CycleSnapshotMailbox& status,
                    const ShellyMeterSnapshot* meters = nullptr,
                    const native::BleClimateScanner* discovery = nullptr,
                    storage::Stage27TelemetryLogger* history = nullptr) noexcept
      : wifi_(wifi), status_(status), meters_(meters), discovery_(discovery), history_(history) {}
  static constexpr std::uint32_t taskStackBytes() noexcept {
    return 4096U;
  }
  static constexpr std::uint32_t serverStackBytes() noexcept {
    return 8192U;
  }
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  bool bindRfService(LocalRfSocketService& service) noexcept;
  bool armRfCommand(output::OutputEndpointId endpoint, output::BinaryOutputState state) noexcept;
  // Main-owner physical approval only; no HTTP ingress calls these methods.
  std::uint64_t preparePhysicalRfApproval(output::OutputMaintenanceControl& owner,
                                          output::OutputEndpointId endpoint,
                                          output::BinaryOutputState state, bool rf_ready) noexcept;
  bool completePhysicalRfApproval(std::uint64_t service, output::OutputEndpointId endpoint,
                                  output::BinaryOutputState state, bool rf_ready) noexcept;
  void revokeRfCommand() noexcept;
  void beforeMaintenanceTick(bool rf_ready) noexcept;
  void afterMaintenanceTick(bool rf_ready) noexcept;
#endif
  bool issueOwnerProof(LocalSessionToken& secret, SessionAdmission& admission,
                       std::uint64_t& now) noexcept {
    return owner_proof_.issuePhysical(secret, admission, now);
  }
  void revokeOwnerProof() noexcept {
    owner_proof_.revoke();
  }
  void clearOwnerProof(LocalSessionToken& token) const noexcept {
    owner_proof_.clear(token);
  }
  const RuntimeOwnerCommandIngress& ownerIngress() const noexcept {
    return owner_proof_.ingress();
  }
  bool bindProfileOwner(profile::IpoProfileActivationTransaction& transaction) noexcept {
    if (task_ || profile_api_)
      return false;
    profile_api_.emplace(transaction, owner_proof_.sessions(), ownerObservation, this);
    return true;
  }
  bool profileWorkPending() const noexcept {
    return owner_proof_.profileWorkPending();
  }
  bool profilePausePending() const noexcept {
    return owner_proof_.profilePausePending();
  }
  void serviceProfileOwner(bool transport_drained = true, bool pause_only_drain = false) noexcept {
    if (profile_api_)
      (void)owner_proof_.serviceProfile(
          [&](const IpoAdminRequest& r) { return profile_api_->handle(r); }, transport_drained,
          pause_only_drain);
  }
  bool begin() noexcept;
  ServerStartResult start() noexcept;
  bool stop() noexcept;

private:
  static void entry(void* context) noexcept;
  static esp_err_t dispatch(httpd_req_t* request) noexcept;
#ifdef BLOOMML_LOCAL_RF_MAINTENANCE
  std::uint64_t liveService() const noexcept;
  std::uint64_t liveRfEpoch() const noexcept;
  esp_err_t rfSocketRequest(httpd_req_t& request, std::uint64_t service) noexcept;
  LocalRfSocketService* rf_service_{};
  LocalRfCommandAdmission rf_admission_{};
#endif
  static bool ownerEntropy(LocalSessionToken& token) noexcept;
  static LoginObservation ownerObservation(const void* panel) noexcept;
  esp_err_t ownerOutputRequest(httpd_req_t& request, std::uint64_t service) noexcept;
  esp_err_t ownerProfileRequest(httpd_req_t& request, std::uint64_t service) noexcept;
  bool hostMatches(httpd_req_t& request) const noexcept;
  bool setupClient(httpd_req_t& request, bool require_origin) const noexcept;
  const NativeAdminAsset* findAsset(std::string_view target) const noexcept;

  RuntimeWifiProvisioningTask& wifi_;
  const CycleSnapshotMailbox& status_;
  const ShellyMeterSnapshot* const meters_;
  const native::BleClimateScanner* const discovery_;
  storage::Stage27TelemetryLogger* const history_;
  ServerOwner owner_{};
  LocalOwnerProofService owner_proof_{ownerEntropy, ownerObservation, this};
  httpd_handle_t handle_{};
  TaskHandle_t task_{};
  const NativeAdminAsset* assets_{};
  std::size_t count_{};
  static constexpr std::size_t kResponseBytes = 16384U;
  char* response_{};
  char* profile_wire_{};
  std::optional<IpoAdminApi> profile_api_{};
};

} // namespace growbox::app::climate_io::runtime::admin
