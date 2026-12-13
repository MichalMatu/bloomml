#pragma once

#include "climate/output/OutputIntents.h"
#include "climate/output/lifecycle/OutputSupervisorLifecycle.h"
#include "climate/output/policy/OutputPolicyConfig.h"

#include <cstdint>

namespace growbox::app::output {

enum class OutputManualRequestStatus : std::uint8_t {
  Accepted = 0U,
  Busy,
  ModeDenied,
  InvalidRole,
  InvalidState,
  InvalidConfiguration,
};

struct OutputManualRequestReport {
  OutputManualRequestStatus status = OutputManualRequestStatus::InvalidConfiguration;
  SupervisorMode mode = SupervisorMode::BootLocked;
  OutputEndpointRole role = OutputEndpointRole::ScheduledLight;
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  BinaryOutputState state = BinaryOutputState::Off;
  std::uint64_t sequence = 0U;
};

// Typed command from the future authenticated owner ingress. The live context
// is supplied independently by the serialized runtime owner, never by the wire.
enum class OwnerOutputAction : std::uint8_t { Auto, ManualOff, ManualOn };
enum class OwnerOutputStatus : std::uint8_t {
  Accepted,
  NotAdmitted,
  Expired,
  StaleContext,
  StaleRevision,
  BindingMismatch,
  InvalidAction,
  ModeDenied,
  InvalidConfiguration
};

struct OwnerOutputCommand {
  std::uint64_t boot_id{};
  std::uint64_t configuration_generation{};
  std::uint64_t session_epoch{};
  std::uint64_t lifecycle_generation{};
  std::uint64_t expected_revision{};
  std::uint64_t deadline_ms{};
  OutputEndpointRole role = OutputEndpointRole::ExhaustFan;
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  OwnerOutputAction action = OwnerOutputAction::Auto;
};

struct OwnerOutputContext {
  std::uint64_t boot_id{};
  std::uint64_t configuration_generation{};
  std::uint64_t session_epoch{};
  std::uint64_t now_ms{};
  // Set only by the actual owner after independent hardware/role admission.
  bool output_admitted{};
};

struct OwnerOutputMode {
  bool valid{};
  bool manual{};
  BinaryOutputState requested = BinaryOutputState::Off;
  OutputEndpointId endpoint = kInvalidOutputEndpoint;
  std::uint64_t lifecycle_generation{};
  std::uint64_t revision{};
};

struct OwnerOutputResult {
  OwnerOutputStatus status = OwnerOutputStatus::NotAdmitted;
  OwnerOutputMode mode{};
};

class OutputManualControl final {
public:
  OutputManualControl(const OutputPolicyConfig& policy,
                      const OutputSupervisorLifecycle& lifecycle) noexcept;

  bool valid() const noexcept {
    return valid_;
  }
  bool reconfigure(const OutputPolicyConfig& policy) noexcept {
    if (lifecycle_.mode() != SupervisorMode::BootLocked ||
        validateOutputPolicyConfig(policy) != OutputPolicyConfigStatus::Ok)
      return false;
    policy_ = policy;
    pending_intent_ = {};
    held_intent_ = {};
    pending_ = false;
    endpoint_revisions_ = {};
    lifecycle_generation_ = lifecycle_.generation();
    valid_ = lifecycle_.valid();
    return valid_;
  }
  bool pending() const noexcept {
    return pending_ && generationCurrent();
  }
  SupervisorMode mode() const noexcept {
    return lifecycle_.mode();
  }

  OutputManualRequestReport request(OutputEndpointRole role, BinaryOutputState state,
                                    std::uint64_t monotonic_ms) noexcept;
  // Called on the existing control owner thread. Explicit state selection
  // atomically acquires per-endpoint manual ownership until returnToAuto.
  // Never restores an override across a lifecycle generation change.
  OutputManualRequestReport requestHeld(OutputEndpointRole role, BinaryOutputState state,
                                        std::uint64_t monotonic_ms) noexcept;
  bool returnToAuto(OutputEndpointRole role) noexcept;
  bool held(OutputEndpointRole role) const noexcept;
  bool consume(ManualIntent& intent) noexcept;
  // Same serialized owner as requestHeld/consume. No transport execution,
  // authentication, NVS writes or safety-policy override in this boundary.
  OwnerOutputMode ownerMode(OutputEndpointRole role) const noexcept;
  OwnerOutputMode endpointMode(OutputEndpointId endpoint) const noexcept;
  OwnerOutputResult applyOwnerCommand(const OwnerOutputCommand& command,
                                      const OwnerOutputContext& live) noexcept;

private:
  static bool validState(BinaryOutputState state) noexcept;
  std::uint64_t nextSequence() noexcept;
  bool generationCurrent() const noexcept;
  void reconcileGeneration() noexcept;

  OutputPolicyConfig policy_{};
  const OutputSupervisorLifecycle& lifecycle_;
  ManualIntent pending_intent_{};
  ManualIntent held_intent_{};
  std::uint64_t lifecycle_generation_{0U};
  bool valid_{false};
  bool pending_{false};
  std::uint64_t sequence_{0U};
  std::array<std::uint64_t, kOutputEndpointCapacity> endpoint_revisions_{};
};

} // namespace growbox::app::output
