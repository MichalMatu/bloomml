#pragma once
#include "climate/application/ClimateApplication.h"
#include "climate/input/ConfiguredClockSource.h"
#include "climate/runtime/core/RealInputRuntimeComposition.h"
#include "climate/runtime/core/RuntimeOutputAdmission.h"
#include "climate/runtime/network/LocalShellyDiagnostic.h"
#include "climate/runtime/network/LocalShellyObservationRequest.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include "climate/runtime/profile/RfOutputCatalog.h"
#include "climate/runtime/profile/ShellyIdentityStore.h"
#include "climate/runtime/profile/ShellyRuntimeBindingApply.h"
#include <esp_timer.h>

namespace growbox::app::climate_io::runtime::profile {

// Runs exclusively on the existing runtime owner. Trusted observation
// identities originate from explicit physical enrollment, never compiled
// diagnostic defaults or IP address alone. Authenticated profile Apply
// selects the actuator roles; qualification and normal execution are separate.
class RuntimeNeutralActivationGate final : public IpoActivationSafetyGate {
public:
  RuntimeNeutralActivationGate(bool enabled, RuntimeOutputOwner& owner,
                               output::ConfiguredOutputEquipment& equipment,
                               RuntimeExecutionStatus& execution, RuntimeInputRegistry& inputs,
                               ConfiguredClockSource& clock,
                               ConfiguredScheduleConfigSource& schedule,
                               LocalShellyDiagnostic& shelly,
                               const RuntimeWifiProvisioningTask& wifi) noexcept
      : enabled_(enabled), owner_(owner), equipment_(equipment), execution_(execution),
        inputs_(inputs), clock_(clock), schedule_(schedule), shelly_(shelly), wifi_(wifi) {}

  void bindApplication(ClimateApplication& application) noexcept {
    application_ = &application;
  }
  void bindRf(const output::ConfiguredOutputEquipment::Bindings& catalog, std::size_t count,
              bool ready, rf433::Rf433OutputTransport& transport) noexcept {
    if (!enabled_)
      return;
    (void)rf_.bind(catalog, count, ready, &transport);
    owner_.transport().bindDispatchAdmission(admitSync, this);
  }
  void restoreShellyIdentities() noexcept {
    if (!enabled_ || active_ || execution_.transport_available)
      return;
    ShellyReadOnlyTargets stored{};
    if (identity_store_.load(stored) == ShellyIdentityStore::Result::Ok &&
        (!stored.count || shelly_.requestTargets(stored)))
      enrolled_shelly_ = stored;
    // This restores only read-only observations. No Apply, no transport
    // authority, no session and no physical state is reconstructed.
  }
  bool configureShellyIdentity(std::string_view body, bool enroll) noexcept override {
    std::uint32_t encoded{};
    ::growbox::ipo::ShellyLocator locator{};
    if (!enabled_ || !quiesced() || !::growbox::ipo::parseShellyLocator(body, encoded) ||
        !::growbox::ipo::decodeShellyLocator(encoded, locator))
      return false;
    ShellyReadOnlyLocation target{};
    const auto find = [&](const ShellyReadOnlyTargets& targets) {
      for (std::size_t i = 0; i < targets.count; ++i) {
        const auto& item = targets.locations[i];
        if (item.ipv4 == locator.ipv4 && item.channel.component == locator.component) {
          target = item;
          target.channel.actuator = false;
          return true;
        }
      }
      return false;
    };
    if (!find(enrolled_shelly_) && !find(shelly_.configuration().targets)) {
      if (enroll ||
          !shelly_.identify(locator.ipv4, locator.component, nowMs(), wifi_.readiness(), target))
        return false;
    }
    if (enroll) {
      if (ShellyIdentityStore::contains(enrolled_shelly_, target))
        return true;
      auto pins = enrolled_shelly_;
      if (pins.count >= pins.locations.size())
        return false;
      pins.locations[pins.count++] = target;
      // Existing pin validation rejects conflicting MAC/IP or channel.
      return pins.valid() && enrollShelly(pins, nowMs());
    }
    auto catalog = shelly_.configuration();
    if (ShellyIdentityStore::contains(catalog.targets, target))
      return true;
    if (catalog.targets.count >= catalog.targets.locations.size())
      return false;
    // Preserve all actual actuator bindings; append only a meter-only
    // target through the existing drained worker and normal read-only probe.
    const auto index = catalog.targets.count++;
    catalog.targets.locations[index] = target;
    for (std::size_t n = 0U; n < catalog.targets.locations.size(); ++n) {
      const auto endpoint = static_cast<output::OutputEndpointId>(0x8000U + n);
      bool used = false;
      for (std::size_t j = 0U; j < index; ++j)
        used |= catalog.endpoints[j] == endpoint;
      if (!used) {
        catalog.endpoints[index] = endpoint;
        break;
      }
    }
    return catalog.valid() && shelly_.replaceConfiguration(catalog);
  }
  bool enrollShelly(const ShellyReadOnlyTargets& requested, std::uint64_t now) noexcept {
    if (!enabled_ || !quiesced() || !shelly_.drained() || (requested.count && !requested.valid()))
      return false;
    const auto& catalog = shelly_.configuration();
    const auto wifi = wifi_.readiness();
    // Never withdraw identity from still configured physical endpoints.
    for (std::size_t i = 0; i < catalog.targets.count; ++i)
      if (catalog.targets.locations[i].channel.actuator &&
          !ShellyIdentityStore::contains(requested, catalog.targets.locations[i]))
        return false;
    for (std::size_t i = 0; i < requested.count; ++i) {
      const auto& target = requested.locations[i];
      if (target.channel.actuator)
        return false;
      if (ShellyIdentityStore::contains(enrolled_shelly_, target))
        continue; // An unchanged durable pin does not need re-enrollment.
      if (!wifi.ready || !wifi.generation)
        return false;
      bool found = false;
      for (std::size_t j = 0; j < catalog.targets.count; ++j) {
        const auto& observed_target = catalog.targets.locations[j];
        if (observed_target.ipv4 != target.ipv4 ||
            !output::sameShellyChannel(observed_target.channel, target.channel))
          continue;
        output::ShellySwitchReadback read{};
        std::uint64_t at{};
        if (!shelly_.readObservation(catalog.endpoints[j], now, wifi, read, at) ||
            !read.available || read.output ||
            !output::sameShellyChannel(read.channel, target.channel))
          return false;
        found = true;
      }
      if (!found)
        return false;
    }
    // Called only by the actual local physical owner after inspection of
    // intended hardware. Meter readings alone are not authorization.
    const auto result = identity_store_.save(requested);
    if (result != ShellyIdentityStore::Result::Ok)
      return false;
    enrolled_shelly_ = requested;
    return true;
  }
  void bindBoot(std::uint64_t boot) noexcept {
    if (!admission_.boot_id && boot)
      admission_.boot_id = boot;
    admission_.qualified = qualifies;
    admission_.context = this;
    clearStartupEligibility();
  }
  const RuntimeOutputAdmission& admission() const noexcept {
    return admission_;
  }

  // Serialized main owner, after safety evaluation. A verified neutral
  // transaction is configuration truth only, not a grant to energize.
  void refreshAdmission(const IpoProfileReadback& readback, std::uint64_t now,
                        bool safe_start) noexcept {
    last_safe_start_ = safe_start;
    last_safety_check_ = now;
    if (!enabled_ || !admission_.boot_id || quarantined_ || active_ ||
        !readback.active_is_neutral_ram || !readback.active_ram_generation || !equipment_.valid() ||
        !owner_.valid()) {
      admission_.configuration_generation = 0U;
      return;
    }
    const auto generation = readback.active_ram_generation;
    if (admission_.configuration_generation != generation) {
      // Only a new verified graph may establish fresh startup authority.
      if (execution_.transport_available || execution_.output_ready)
        return;
      admission_.configuration_generation = generation;
      started_generation_ = 0U;
      clearStartupEligibility();
    }
    const auto mode = owner_.lifecycle().mode();
    if (resume_required_ || !safe_start || !application_ ||
        (mode != output::SupervisorMode::BootLocked && mode != output::SupervisorMode::Automatic))
      return;
    const auto wifi = wifi_.readiness();
    const auto& policy = equipment_.policy();
    for (std::size_t i = 0U; i < policy.count; ++i) {
      const auto endpoint = policy.endpoints[i].endpoint;
      const auto* route = equipment_.route(endpoint);
      if (!route || admission_.eligible.allows(endpoint))
        continue;
      if (route->driver == ::growbox::ipo::Driver::Rf433BinarySocket) {
        if (!rf_.ready(*route))
          continue;
      } else {
        output::ShellySwitchReadback status{};
        std::uint64_t observed{};
        if (!wifi.ready || !wifi.generation ||
            route->driver != ::growbox::ipo::Driver::ShellySwitchMeter ||
            !shelly_.transport().admitsSupervisor(endpoint) || !pinnedShellyRoute(endpoint) ||
            !shelly_.readObservation(endpoint, now, wifi, status, observed) || !status.available ||
            status.output || !shelly_.transport().hasFreshEvidence(endpoint, now))
          continue;
        admitted_station_[i] = wifi.generation;
      }
      admission_.eligible.endpoints[admission_.eligible.count++] = endpoint;
    }
    if (started_generation_ == generation || !admission_.eligible.count)
      return;
    started_generation_ = generation;
    // Reset observation-only process fault latch once for this newly
    // qualified generation. Never clear a genuine supervisor fault.
    application_->reset();
    freshly_rebound_ = false;
    execution_.transport_available = true;
    execution_.output_ready = false;
  }
  bool storedIdentityMatches(const DurableIpoProfile& candidate) const noexcept override {
    return enabled_ && identity_store_.profileMatches(candidate, enrolled_shelly_);
  }
  bool sealStoredIdentity(const DurableIpoProfile& candidate) noexcept override {
    return enabled_ && quiesced() && matchesNeutral(candidate) &&
           identity_store_.sealProfile(candidate, enrolled_shelly_);
  }
  bool automationRequested() const noexcept override {
    const auto mode = owner_.lifecycle().mode();
    return enabled_ && !quarantined_ &&
           (mode == output::SupervisorMode::Automatic ||
            (mode == output::SupervisorMode::BootLocked && !resume_required_));
  }
  bool faultLocked() const noexcept override {
    return quarantined_ || owner_.lifecycle().mode() == output::SupervisorMode::FaultLocked;
  }
  bool requestQuiesce(bool pause) noexcept override {
    if (!enabled_ || active_ || quarantined_ || !application_ ||
        owner_.lifecycle().maintenanceOnly() || !owner_.valid())
      return false;
    const auto now = nowMs();
    const auto mode = owner_.lifecycle().mode();
    if (mode == output::SupervisorMode::BootLocked && !execution_.transport_available) {
      if (!pause &&
          (!resume_required_ || (!equipment_.policy().configured_empty && !safeToChange(now))))
        return false;
      resume_required_ = pause;
      return true;
    }
    if (!execution_.transport_available || !safeToChange(now) ||
        owner_.runtimeLifecycle().transitionActive() ||
        owner_.automationControl().transitionActive() ||
        owner_.maintenanceControl().transitionActive() || owner_.lifecycleExecutor().active() ||
        owner_.supervisorSink().asynchronousPending() || !shelly_.drained())
      return false;
    if (pause && mode == output::SupervisorMode::Disabled)
      return true;
    if (!pause && mode == output::SupervisorMode::Automatic)
      return true;
    if (!pause && mode != output::SupervisorMode::Disabled)
      return false;
    if (pause && mode != output::SupervisorMode::Automatic)
      return false;
    return owner_.automationControl().requestEnabled(!pause);
  }
  ProfileOwnerContext ownerContext() const noexcept override {
    ProfileOwnerContext result{};
    if (!enabled_ || active_ || quarantined_ || !owner_.valid() || !admission_.boot_id ||
        !admission_.configuration_generation)
      return result;
    result.boot_id = admission_.boot_id;
    result.configuration_generation = admission_.configuration_generation;
    const auto now = nowMs();
    const auto& policy = equipment_.policy();
    for (std::size_t i = 0; i < policy.count; ++i) {
      const auto& endpoint = policy.endpoints[i];
      const auto* route = equipment_.route(endpoint.endpoint);
      auto& row = result.endpoints[result.count++];
      row.mode = owner_.manualControl().endpointMode(endpoint.endpoint);
      row.role = endpoint.role;
      if (const auto* configured = equipment_.configured(endpoint.endpoint)) {
        row.locator = configured->physical_locator;
        row.min_on_ms = configured->min_on_ms;
        row.min_off_ms = configured->min_off_ms;
      }
      row.admitted = row.mode.valid && execution_.output_ready &&
                     owner_.lifecycle().mode() == output::SupervisorMode::Automatic &&
                     admission_.permits(endpoint.endpoint, now) &&
                     (route && (route->driver == ::growbox::ipo::Driver::Rf433BinarySocket ||
                                shelly_.transport().admitsSupervisor(endpoint.endpoint)));
    }
    return result;
  }
  bool quiesced() const noexcept override {
    if (!enabled_ || active_ || quarantined_ || !owner_.canReconfigure(false) || !shelly_.drained())
      return false;
    if (equipment_.policy().configured_empty && !execution_.transport_available)
      return owner_.lifecycle().mode() == output::SupervisorMode::BootLocked;
    if (!safeToChange(nowMs()))
      return false;
    if (!execution_.transport_available)
      return owner_.lifecycle().mode() == output::SupervisorMode::BootLocked &&
             (freshly_rebound_ || oldOutputsOff(nowMs()));
    return owner_.lifecycle().mode() == output::SupervisorMode::Disabled && oldOutputsOff(nowMs());
  }
  bool neutralRamSupported() const noexcept override {
    return enabled_;
  }
  const bool& persistenceSuspended() const noexcept {
    return persistence_suspended_;
  }

  bool begin(const DurableIpoProfile& candidate) noexcept override {
    const bool prepared = prepare(candidate, false);
    pending_is_new_ = prepared;
    return prepared;
  }
  bool beginStoredBoot(const DurableIpoProfile& candidate) noexcept override {
    pending_is_new_ = false;
    return equipment_.policy().configured_empty && prepare(candidate, true);
  }

private:
  bool prepare(const DurableIpoProfile& candidate, bool stored_boot) noexcept {
    if (!enabled_ || active_ || quarantined_ || !application_ || !quiesced())
      return false;
    NeutralClimateProfile draft{};
    if (!restoreNeutralDraft(candidate, draft) || !supportedInputs(draft.inventory))
      return false;
    const auto wifi = wifi_.readiness();

    const auto now = nowMs();
    auto catalog = shelly_.configuration();
    if (catalog.targets.count && !catalog.valid())
      return false;
    // Only selected actuators with a verified physical binding can be prepared.
    const auto plan = ::growbox::ipo::buildOutputPlan(draft.inventory);
    if (!plan.valid() || !rf_.prepare(draft.inventory, pending_rf_))
      return false;
    bool needs_station = false;
    for (std::size_t i = 0; i < plan.count; ++i)
      needs_station |= plan.entries[i].driver == ::growbox::ipo::Driver::ShellySwitchMeter;
    for (std::size_t i = 0; i < catalog.targets.count; ++i)
      needs_station |= catalog.targets.locations[i].channel.actuator;
    if (!stored_boot && needs_station && (!wifi.ready || !wifi.generation))
      return false;
    for (std::size_t i = 0U; i < catalog.targets.count; ++i)
      catalog.targets.locations[i].channel.actuator = false;
    for (std::size_t i = 0U; i < plan.count; ++i) {
      const auto& item = plan.entries[i];
      if (item.driver == ::growbox::ipo::Driver::Rf433BinarySocket) {
        if (!stored_boot && !rf_.radioReady())
          return false;
        continue;
      }
      if (item.driver != ::growbox::ipo::Driver::ShellySwitchMeter)
        return false;
      ::growbox::ipo::ShellyLocator locator{};
      if (!::growbox::ipo::decodeShellyLocator(item.physical_locator, locator))
        return false;
      bool found = false;
      for (std::size_t j = 0U; j < catalog.targets.count; ++j) {
        auto& target = catalog.targets.locations[j];
        if (target.ipv4 != locator.ipv4 || target.channel.component != locator.component)
          continue;
        if (!ShellyIdentityStore::contains(enrolled_shelly_, target))
          return false;
        output::ShellySwitchReadback observation{};
        std::uint64_t observed{};
        if (!stored_boot &&
            (!shelly_.readObservation(catalog.endpoints[j], now, wifi, observation, observed) ||
             !observation.available ||
             !output::sameShellyChannel(target.channel, observation.channel) || observation.output))
          return false;
        target.channel.actuator = true;
        found = true;
      }
      if (!found)
        return false;
    }
    // Never discard an existing active actuator while its actual relay
    // state is ON/unknown. No power reading is treated as isolation.
    const auto& old_worker = shelly_.configuration();
    for (std::size_t i = 0U; i < old_worker.targets.count; ++i) {
      if (stored_boot || !old_worker.targets.locations[i].channel.actuator)
        continue;
      output::ShellySwitchReadback observed{};
      std::uint64_t observed_at{};
      if (!shelly_.readObservation(old_worker.endpoints[i], now, wifi, observed, observed_at) ||
          observed.output)
        return false;
    }
    const auto prepared = prepareRuntimeEquipment(draft, pending_rf_.bindings, pending_rf_.count,
                                                  catalog, async_route_);
    if (!prepared.valid())
      return false;
    pending_ = prepared;
    // Retain unselected enrolled channels as meter-only observations.
    // They never appear as an executable equipment endpoint.
    pending_.shelly = prepared.shelly;
    for (std::size_t i = 0; i < catalog.targets.count; ++i) {
      const auto& item = catalog.targets.locations[i];
      if (item.channel.actuator)
        continue;
      auto& target = pending_.shelly;
      if (target.targets.count >= target.targets.locations.size())
        return false;
      const auto j = target.targets.count++;
      target.targets.locations[j] = item;
      target.endpoints[j] = catalog.endpoints[i];
    }
    if (pending_.shelly.targets.count && !pending_.shelly.valid())
      return false;
    previous_equipment_ = equipment_;
    previous_rf_ = rf_.selection();
    previous_inventory_ = inputs_.inventory();
    previous_worker_ = old_worker;
    previous_temperature_ = schedule_.temperatureEnabled();
    previous_humidity_ = schedule_.humidityEnabled();
    previous_persistence_ = persistence_suspended_;
    station_ = !stored_boot && needs_station ? wifi.generation : 0U;
    previous_transport_ = execution_.transport_available;
    execution_.transport_available = false;
    execution_.output_ready = false;
    active_ = true;
    equipment_changed_ = worker_changed_ = inputs_changed_ = false;
    return true;
  }

public:
  bool stillSafe() noexcept override {
    const auto wifi = wifi_.readiness();
    return active_ && !quarantined_ && (!station_ || (wifi.ready && wifi.generation == station_)) &&
           !execution_.transport_available && !execution_.output_ready && owner_.canReconfigure() &&
           shelly_.drained() && previous_equipment_ &&
           (previous_equipment_->policy().configured_empty || safeToChange(nowMs()));
  }

  bool applyNeutral(const DurableIpoProfile& candidate) noexcept override {
    if (!stillSafe() || !pending_.valid())
      return false;
    NeutralClimateProfile draft{};
    if (!restoreNeutralDraft(candidate, draft))
      return false;
    persistence_suspended_ = true;
    if (!owner_.replaceQuiesced(*pending_.equipment))
      return false;
    equipment_changed_ = true;
    if (!rf_.activate(pending_rf_))
      return false;
    if (!shelly_.replaceConfiguration(pending_.shelly))
      return false;
    worker_changed_ = true;
    inventory_ = draft.inventory;
    inputs_changed_ = true;
    if (!inputs_.rebind(inventory_) || !clock_.rebind(inventory_))
      return false;
    schedule_.replaceCapabilities(equipment_.capabilities());
    schedule_.replaceGoals(draft.temperature_enabled, draft.humidity_enabled);
    application_->reset();
    if (!matchesNeutral(candidate))
      return false;
    freshly_rebound_ = pending_is_new_;
    resume_required_ = pending_is_new_;
    return true;
  }

  bool matchesNeutral(const DurableIpoProfile& candidate) const noexcept override {
    if (quarantined_ || !equipment_.valid() || !owner_.valid())
      return false;
    // Compare the same ordered fields that the V3 canonical wire encodes.
    // The transaction independently verifies the actual schedule.
    const auto& actual = inputs_.inventory();
    if (candidate.kind != IpoStoredProfileKind::NeutralDraft ||
        validateIpoStoredRecord(candidate) != IpoProfileCodecStatus::Ok ||
        candidate.neutral_temperature_enabled != schedule_.temperatureEnabled() ||
        candidate.neutral_humidity_enabled != schedule_.humidityEnabled() ||
        !sameNeutralInventory(actual, candidate.graph))
      return false;
    const auto plan = ::growbox::ipo::buildOutputPlan(actual);
    if (!plan.valid() || plan.count != equipment_.policy().count)
      return false;
    const auto& worker = shelly_.configuration();
    for (std::size_t i = 0U; i < plan.count; ++i) {
      const auto& entry = plan.entries[i];
      bool found = false;
      for (std::size_t j = 0U; j < equipment_.policy().count; ++j) {
        const auto ep = equipment_.policy().endpoints[j].endpoint;
        const auto* installed = equipment_.configured(ep);
        if (!installed || installed->role != entry.role ||
            installed->physical_locator != entry.physical_locator ||
            installed->driver != entry.driver || installed->min_on_ms != entry.min_on_ms ||
            installed->min_off_ms != entry.min_off_ms)
          continue;
        if (entry.driver == ::growbox::ipo::Driver::Rf433BinarySocket) {
          const auto* route = equipment_.route(ep);
          const auto* device = ::growbox::ipo::findDevice(actual, entry.device_id);
          found = route && device && rf_.matches(*route, *device);
          if (found)
            break;
          continue;
        }
        ::growbox::ipo::ShellyLocator locator{};
        if (!::growbox::ipo::decodeShellyLocator(entry.physical_locator, locator))
          return false;
        for (std::size_t k = 0U; k < worker.targets.count; ++k)
          if (worker.endpoints[k] == ep && worker.targets.locations[k].channel.actuator &&
              worker.targets.locations[k].ipv4 == locator.ipv4 &&
              worker.targets.locations[k].channel.component == locator.component &&
              ShellyIdentityStore::contains(enrolled_shelly_, worker.targets.locations[k]))
            found = true;
      }
      if (!found)
        return false;
    }
    const auto& a_cap = equipment_.capabilities();
    const auto& b_cap = schedule_.capabilities();
    return a_cap.heater == b_cap.heater && a_cap.cooler == b_cap.cooler &&
           a_cap.exhaust_fan == b_cap.exhaust_fan && a_cap.humidifier == b_cap.humidifier &&
           a_cap.dehumidifier == b_cap.dehumidifier && a_cap.co2_doser == b_cap.co2_doser;
  }

  bool restoreNeutral() noexcept override {
    freshly_rebound_ = false;
    if (!active_ || !previous_equipment_ || !stillSafe())
      return false;
    if (worker_changed_ && !shelly_.replaceConfiguration(previous_worker_))
      return false;
    if (equipment_changed_ &&
        (!owner_.replaceQuiesced(*previous_equipment_) || !rf_.activate(previous_rf_)))
      return false;
    if (inputs_changed_) {
      inventory_ = previous_inventory_;
      if (!inputs_.rebind(inventory_) || !clock_.rebind(inventory_))
        return false;
    }
    schedule_.replaceCapabilities(equipment_.capabilities());
    schedule_.replaceGoals(previous_temperature_, previous_humidity_);
    // Recreated output state must never be written to the legacy journal.
    persistence_suspended_ = previous_persistence_ || equipment_changed_;
    // A rollback may restore the old configuration without changing the
    // schedule generation. Invalidate prior startup authorization anyway.
    if (equipment_changed_ || worker_changed_ || inputs_changed_) {
      started_generation_ = 0U;
      clearStartupEligibility();
      resume_required_ = true;
    }
    application_->reset();
    return owner_.valid() && equipment_.valid();
  }
  void emergencyLock() noexcept override {
    freshly_rebound_ = false;
    quarantined_ = true;
    execution_.transport_available = execution_.output_ready = false;
    (void)owner_.lifecycle().apply(output::OutputLifecycleCommand::EnterFault);
  }
  void end() noexcept override {
    // If the transaction ended before mutation, restore the previous
    // disabled graph's safety authority. Never silently rearm automation.
    if (active_ && previous_transport_ && !equipment_changed_ && !worker_changed_ &&
        !inputs_changed_ && !quarantined_ && owner_.valid() &&
        owner_.lifecycle().mode() == output::SupervisorMode::Disabled) {
      execution_.transport_available = true;
      execution_.output_ready = false;
    }
    previous_transport_ = false;
    active_ = false;
    pending_ = {};
    previous_equipment_.reset();
  }

private:
  void clearStartupEligibility() noexcept {
    admission_.eligible = {};
    admission_.eligible.restricted = true;
    admitted_station_.fill(0U);
  }
  bool safeToChange(std::uint64_t now) const noexcept {
    return last_safe_start_ && now >= last_safety_check_ && now - last_safety_check_ <= 2000U;
  }
  bool oldOutputsOff(std::uint64_t now) const noexcept {
    const auto wifi = wifi_.readiness();

    const auto& config = shelly_.configuration();
    const auto& policy = equipment_.policy();
    for (std::size_t i = 0; i < policy.count; ++i) {
      const auto endpoint = policy.endpoints[i].endpoint;
      const auto* route = equipment_.route(endpoint);
      if (route && route->driver == ::growbox::ipo::Driver::Rf433BinarySocket) {
        // One-way RF: require the actual most recent OFF transmission,
        // never restored history or an inferred physical relay state.
        const auto* state = owner_.stateStore().find(endpoint);
        if (!state || !state->has_attempt ||
            state->last_attempt.state != output::BinaryOutputState::Off ||
            state->last_transport.status != output::TransportStatus::Completed ||
            state->last_transport.error != output::TransportError::None)
          return false;
        continue;
      }
      if (!wifi.ready || !wifi.generation)
        return false;
      bool found = false;
      for (std::size_t j = 0; j < config.targets.count; ++j) {
        if (config.endpoints[j] != endpoint || !config.targets.locations[j].channel.actuator)
          continue;
        output::ShellySwitchReadback status{};
        std::uint64_t observed{};
        if (!shelly_.readObservation(endpoint, now, wifi, status, observed) || !status.available ||
            status.output ||
            !output::sameShellyChannel(config.targets.locations[j].channel, status.channel))
          return false;
        found = true;
      }
      if (!found)
        return false;
    }
    return true;
  }
  static bool admitSync(void* context, const output::OutputCommand& command) noexcept {
    auto& self = *static_cast<RuntimeNeutralActivationGate*>(context);
    const auto* route = self.equipment_.route(command.endpoint);
    return route && route->driver == ::growbox::ipo::Driver::Rf433BinarySocket &&
           self.admission_.permits(command.endpoint, nowMs()) && self.rf_.ready(*route);
  }
  static bool qualifies(const void* context, output::OutputEndpointId endpoint,
                        std::uint64_t generation, std::uint64_t) noexcept {
    const auto& self = *static_cast<const RuntimeNeutralActivationGate*>(context);
    if (!self.enabled_ || self.quarantined_ || self.active_ ||
        self.started_generation_ != generation ||
        self.admission_.configuration_generation != generation ||
        !self.admission_.eligible.allows(endpoint) || !self.execution_.transport_available ||
        !self.owner_.valid())
      return false;
    const auto* route = self.equipment_.route(endpoint);
    if (!route)
      return false;
    if (route->driver == ::growbox::ipo::Driver::Rf433BinarySocket)
      return self.rf_.ready(*route);
    if (route->driver != ::growbox::ipo::Driver::ShellySwitchMeter)
      return false;
    const auto wifi = self.wifi_.readiness();
    if (!wifi.ready || !wifi.generation || !self.pinnedShellyRoute(endpoint))
      return false;
    const auto& policy = self.equipment_.policy();
    for (std::size_t i = 0; i < policy.count; ++i)
      if (policy.endpoints[i].endpoint == endpoint)
        return wifi.generation == self.admitted_station_[i];
    return false;
  }
  bool pinnedShellyRoute(output::OutputEndpointId endpoint) const noexcept {
    const auto* route = equipment_.route(endpoint);
    if (!route || route->driver != ::growbox::ipo::Driver::ShellySwitchMeter)
      return false;
    const auto& config = shelly_.configuration();
    ::growbox::ipo::ShellyLocator locator{};
    if (!::growbox::ipo::decodeShellyLocator(route->locator, locator))
      return false;
    for (std::size_t i = 0; i < config.targets.count; ++i) {
      const auto& target = config.targets.locations[i];
      if (config.endpoints[i] == endpoint && target.channel.actuator &&
          target.ipv4 == locator.ipv4 && target.channel.component == locator.component &&
          ShellyIdentityStore::contains(enrolled_shelly_, target))
        return true;
    }
    return false;
  }
  static std::uint64_t nowMs() noexcept {
    return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000U;
  }
  static bool supportedInputs(const ::growbox::ipo::Inventory& inventory) noexcept {
    using ::growbox::ipo::Driver;
    for (std::size_t i = 0U; i < inventory.device_count; ++i) {
      const auto& d = inventory.devices[i];
      if (!d.enabled)
        continue;
      if ((d.driver == Driver::Tp357 && d.physical_locator == 1U) ||
          (d.driver == Driver::Xiaomi && d.physical_locator == 2U) ||
          (d.driver == Driver::Scd41 && d.physical_locator == 0x62U) ||
          (d.driver == Driver::Ds3231 && d.physical_locator == 0x68U) ||
          d.driver == Driver::ShellySwitchMeter || d.driver == Driver::ShellyMeter ||
          d.driver == Driver::Rf433BinarySocket)
        continue;
      return false;
    }
    // Meter data is not yet a configured process input. Do not claim a
    // signal role is executable merely because its device can be observed.
    for (std::size_t i = 0U; i < inventory.signal_count; ++i) {
      const auto* device = ::growbox::ipo::findDevice(inventory, inventory.signals[i].device_id);
      if (!device || device->driver == Driver::ShellyMeter ||
          device->driver == Driver::ShellySwitchMeter)
        return false;
    }
    return true;
  }
  bool enabled_{};
  RuntimeOutputOwner& owner_;
  output::ConfiguredOutputEquipment& equipment_;
  RuntimeExecutionStatus& execution_;
  RuntimeInputRegistry& inputs_;
  ConfiguredClockSource& clock_;
  ConfiguredScheduleConfigSource& schedule_;
  LocalShellyDiagnostic& shelly_;
  const RuntimeWifiProvisioningTask& wifi_;
  ClimateApplication* application_{};
  AsyncOnlyOutputRoute async_route_{};
  RfOutputCatalog rf_{};
  RfOutputCatalog::Selection pending_rf_{}, previous_rf_{};
  ShellyIdentityStore identity_store_{};
  ShellyReadOnlyTargets enrolled_shelly_{};
  ::growbox::ipo::Inventory inventory_{}, previous_inventory_{};
  RuntimeEquipmentCandidate pending_{};
  std::optional<output::ConfiguredOutputEquipment> previous_equipment_{};
  ShellyCommissioningConfig previous_worker_{};
  RuntimeOutputAdmission admission_{};
  std::uint64_t started_generation_{};
  std::uint64_t last_safety_check_{};
  bool last_safe_start_{}, previous_transport_{}, resume_required_{};
  std::array<std::uint32_t, output::kOutputEndpointCapacity> admitted_station_{};
  std::uint32_t station_{};
  bool active_{}, quarantined_{}, persistence_suspended_{};
  bool previous_temperature_{}, previous_humidity_{}, previous_persistence_{};
  bool equipment_changed_{}, worker_changed_{}, inputs_changed_{};
  bool pending_is_new_{}, freshly_rebound_{};
};
} // namespace growbox::app::climate_io::runtime::profile
