#pragma once

#include "IpoInputReadingRegistry.h"
#include "climate/ClimateRuntimeController.h"
#include "climate/application/ClimateSnapshotContract.h"
#include "climate/output/OutputTransport.h"
#include "climate/runtime/profile/NeutralClimateProjection.h"

#include <array>
#include <cassert>
#include <limits>
#include <tuple>
#include <vector>

namespace bloomml::test_lab {
namespace ipo = growbox::ipo;
namespace io = growbox::app::climate_io;
namespace runtime = io::runtime;
namespace profile = runtime::profile;
namespace output = growbox::app::output;
namespace climate = growbox::climate;

struct ScenarioFrame {
  const char* id;
  std::uint64_t time_ms;
  std::uint8_t hour;
  double temperature_c;
  double humidity_pct;
  double co2_ppm;
  std::uint64_t temperature_age_ms;
  bool transport_fails;
};

inline std::array<ScenarioFrame, 4> mintFaultSequence(std::uint64_t timeout_ms) {
  return {{{"day", 300000U, 12U, 24.0, 58.0, 1900.0, 0U, false},
           {"night", 301000U, 23U, 24.0, 58.0, 1900.0, 0U, false},
           {"stale", 302000U, 23U, 24.0, 58.0, 1900.0, timeout_ms + 1U, false},
           {"transport_failure", 600000U, 23U, 24.0, 58.0, 1900.0, timeout_ms + 1U, true}}};
}

// New cross-layer thermal scenario: continuous recovery is interrupted by
// stale temperature; virtual timestamps bracket the exact hold boundary.
inline std::array<ScenarioFrame, 9> mintThermalSequence(std::uint64_t timeout_ms) {
  return {{{"thermal_nominal", 300000U, 12U, 24.0, 58.0, 900.0, 0U, false},
           {"thermal_trip", 301000U, 12U, 28.0, 58.0, 900.0, 0U, false},
           {"thermal_cool", 302000U, 12U, 26.0, 58.0, 900.0, 0U, false},
           {"thermal_interrupted", 400000U, 12U, 26.0, 58.0, 900.0, timeout_ms + 1U, false},
           {"thermal_restart", 401000U, 12U, 26.0, 58.0, 900.0, 0U, false},
           {"thermal_old_deadline", 902000U, 12U, 26.0, 58.0, 900.0, 0U, false},
           {"thermal_before_hold", 1000999U, 12U, 26.0, 58.0, 900.0, 0U, false},
           {"thermal_recovered", 1001000U, 12U, 26.0, 58.0, 900.0, 0U, false},
           {"thermal_retrip", 1002000U, 12U, 28.0, 58.0, 900.0, 0U, false}}};
}

// Host fixture only: substitute readings and time, preserve selector,
// schedule projection, Process and the configured supervisor.
class ProfileSnapshot final : public io::ClimateSnapshotProvider {
public:
  ProfileSnapshot(const profile::DurableIpoProfile& p, climate::ClimateCapabilities caps)
      : compiled_(compile(p)), readings_(compiled_.profile.inventory), caps_(caps) {}
  bool snapshot(std::uint64_t, io::ClimateInputSnapshot& out) noexcept override {
    readings_.clear();
    assert(readings_.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Temperature,
                               frame.temperature_c, frame.temperature_age_ms, true));
    assert(readings_.recordFor(ipo::Driver::Tp357, 1U, ipo::Channel::Humidity, frame.humidity_pct,
                               0U, true));
    assert(
        readings_.recordFor(ipo::Driver::Scd41, 0x62U, ipo::Channel::Co2, frame.co2_ppm, 0U, true));
    profile::NeutralInputEvidence evidence{};
    if (!profile::projectNeutralInput(compiled_, readings_, frame.hour, caps_, out, evidence))
      return false;
    last = out;
    return true;
  }
  ScenarioFrame frame{};
  io::ClimateInputSnapshot last{};

private:
  static profile::NeutralCompilation compile(const profile::DurableIpoProfile& p) {
    const auto migration = profile::migrateLegacyClimateProfile(p);
    assert(migration.valid());
    const auto compiled = profile::compileNeutralProfile(migration.profile);
    assert(compiled.valid());
    return compiled;
  }
  const profile::NeutralCompilation compiled_;
  ipo::InputReadingRegistry readings_;
  climate::ClimateCapabilities caps_;
};

using CommandTrace =
    std::vector<std::tuple<std::uint64_t, output::OutputEndpointId, output::BinaryOutputState,
                           output::OutputSource, output::OutputReason, output::TransportStatus,
                           output::TransportError>>;

// Host-only inference double: valid proposal, provider failure, nonfinite
// proposal, then recovery. It never substitutes the production Rule.
class LabShadowInference final : public climate::ClimateInferenceProvider {
public:
  bool infer(const climate::ClimateFeatureVector&,
             climate::ClimatePolicyRequest& request) noexcept override {
    ++calls;
    request.exhaust_fan = 1.0F;
    request.humidifier = 1.0F;
    request.co2_doser = 1.0F;
    if (calls == 2U)
      return false;
    if (calls == 3U)
      request.exhaust_fan = std::numeric_limits<float>::quiet_NaN();
    return true;
  }
  unsigned calls{0U};
};

class RecordingTransport final : public output::OutputTransport {
public:
  output::TxResult send(const output::OutputCommand& command) noexcept override {
    assert(command.endpoint >= 1U && command.endpoint <= 3U);
    ++calls;
    const output::TxResult result =
        fail
            ? output::TxResult{output::TransportStatus::Failed, output::TransportError::Unavailable}
            : output::TxResult{output::TransportStatus::Completed, output::TransportError::None};
    trace.emplace_back(now_ms, command.endpoint, command.state, command.source, command.reason,
                       result.status, result.error);
    return result;
  }
  unsigned calls{0U};
  bool fail{false};
  std::uint64_t now_ms{0U};
  CommandTrace trace{};
};
} // namespace bloomml::test_lab
