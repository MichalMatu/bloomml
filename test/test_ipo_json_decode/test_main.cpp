#include "climate/runtime/profile/IpoProfileJsonDecode.h"
#include "climate/runtime/profile/RfOutputCatalog.h"
#include "climate/runtime/profile/ShellyRuntimeBindingApply.h"
#include <cJSON.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

namespace profile = growbox::app::climate_io::runtime::profile;
namespace ipo = growbox::ipo;
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

static profile::IpoJsonDecodeResult decode(const std::string& json) {
  return profile::decodeIpoDeviceProfileJson(json.data(), json.size(), 1U);
}

static Json parse(const std::string& text) {
  Json value(cJSON_Parse(text.c_str()), cJSON_Delete);
  assert(value);
  return value;
}

static cJSON* member(cJSON* object, const char* key) {
  auto* value = cJSON_GetObjectItemCaseSensitive(object, key);
  assert(value);
  return value;
}

static profile::IpoJsonDecodeResult decodeTree(cJSON* root) {
  char* bytes = cJSON_PrintUnformatted(root);
  assert(bytes);
  const auto result = decode(bytes);
  cJSON_free(bytes);
  return result;
}

static void assertRejected(const profile::IpoJsonDecodeResult& result) {
  assert(result.status != profile::IpoJsonStatus::Ok);
}

// Isolated host-only hooks prove the decoder rejects before allocating.
static std::size_t resourceAllocations = 0U;
static void* countAllocation(std::size_t size) {
  ++resourceAllocations;
  return std::malloc(size);
}

static void testResourceBudget(const std::string& fixture) {
  cJSON_Hooks hooks{countAllocation, std::free};
  cJSON_InitHooks(&hooks);
  const auto rejectWithoutAllocation = [](const std::string& input) {
    resourceAllocations = 0U;
    const auto result = decode(input);
    assert(result.status == profile::IpoJsonStatus::ResourceLimit);
    assert(resourceAllocations == 0U);
  };
  const auto flat = [](std::size_t count) {
    std::string json = "[";
    for (std::size_t i = 0; i < count; ++i) {
      if (i)
        json += ',';
      json += '0';
    }
    return json + ']';
  };
  const auto nested = [](std::size_t depth) {
    return std::string(depth, '[') + "0" + std::string(depth, ']');
  };
  rejectWithoutAllocation(flat(16383U));
  rejectWithoutAllocation(flat(profile::kMaximumIpoJsonStructure + 1U));
  rejectWithoutAllocation(nested(profile::kMaximumIpoJsonDepth + 1U));
  rejectWithoutAllocation(nested(512U));
  resourceAllocations = 0U;
  assertRejected(decode(flat(profile::kMaximumIpoJsonStructure)));
  assert(resourceAllocations > 0U);
  resourceAllocations = 0U;
  assertRejected(decode(nested(profile::kMaximumIpoJsonDepth)));
  assert(resourceAllocations > 0U);
  assert(decode(fixture).status == profile::IpoJsonStatus::Ok);
  assert(fixture.size() <= profile::kMaximumIpoProfileJsonBytes);
  assert(decode(fixture + std::string(profile::kMaximumIpoProfileJsonBytes - fixture.size(), ' '))
             .status == profile::IpoJsonStatus::Ok);
  {
    auto root = parse(fixture);
    auto* label = member(cJSON_GetArrayItem(member(root.get(), "devices"), 0), "label");
    assert(cJSON_SetValuestring(label, "escaped \" quote \\ [ { , ] }"));
    assert(decodeTree(root.get()).status == profile::IpoJsonStatus::Ok);
  }
  cJSON_InitHooks(nullptr);
}

static profile::NeutralCompilation compileTree(cJSON* root) {
  char* bytes = cJSON_PrintUnformatted(root);
  assert(bytes);
  const std::string json(bytes);
  cJSON_free(bytes);
  profile::NeutralCompilation compiled{};
  profile::decodeIpoDeviceProfileJson(json.data(), json.size(), 1U, &compiled);
  return compiled;
}

static void testNeutralCompilation(const std::string& fixture) {
  profile::NeutralCompilation original{};
  profile::decodeIpoDeviceProfileJson(fixture.data(), fixture.size(), 1U, &original);
  assert(original.valid());
  auto root = parse(fixture);
  // The current configuration supports T-only and exhaust without lamp
  // or humidifier.
  auto* rows = member(root.get(), "actuators");
  cJSON_DeleteItemFromArray(rows, 2);
  cJSON_DeleteItemFromArray(rows, 1);
  rows = member(root.get(), "processes");
  cJSON_DeleteItemFromArray(rows, 2);
  cJSON_DeleteItemFromArray(rows, 1);
  rows = member(root.get(), "links");
  cJSON_DeleteItemFromArray(rows, 3);
  cJSON_DeleteItemFromArray(rows, 2);
  cJSON_DeleteItemFromArray(rows, 1);
  rows = member(root.get(), "signals");
  for (int i = 5; i >= 1; --i)
    cJSON_DeleteItemFromArray(rows, i);
  const auto migrated = compileTree(root.get());
  assert(migrated.valid());
  assert(migrated.profile.temperature_enabled);
  assert(!migrated.profile.humidity_enabled);
  assert(migrated.profile.inventory.signal_count == 1U);
  assert(migrated.profile.inventory.actuator_count == 1U);
  assert(decodeTree(root.get()).status == profile::IpoJsonStatus::Ok);
  cJSON_DeleteItemFromArray(member(root.get(), "links"), 1);
  const auto missingSafety = compileTree(root.get());
  assert(!missingSafety.valid());
  assert(missingSafety.status == profile::NeutralProfileStatus::AmbiguousRoute);
  root = parse(fixture);
  cJSON_DeleteItemFromArray(member(root.get(), "links"), 0);
  assert(!compileTree(root.get()).valid());
  assertRejected(decodeTree(root.get()));
}

static void testShellyProfileBindings(const std::string& fixture) {
  namespace rt = growbox::app::climate_io::runtime;
  namespace out = growbox::app::output;
  std::uint32_t code{}, second{};
  ipo::ShellyLocator location{};
  for (const char* valid :
       {"shelly:10.255.255.254:3", "shelly:172.31.0.1:0", "shelly:192.168.255.254:1"}) {
    assert(ipo::parseShellyLocator(valid, code));
    assert(ipo::decodeShellyLocator(code, location));
    assert(ipo::encodeShellyLocator(location) == code);
  }
  for (const char* invalid :
       {"shelly:8.8.8.8:0", "shelly:172.32.0.1:0", "shelly:192.168.1.0:0", "shelly:192.168.1.255:0",
        "shelly:192.168.01.2:0", "shelly:10.0.0.1:4", "shelly:10.0.0.1:0x", "shelly:10.0.0.1:00",
        "shelly:10.0.0.256:0"}) {
    assert(!ipo::parseShellyLocator(invalid, code) && code == 0U);
  }
  assert(!ipo::decodeShellyLocator(0xC0040001U, location));
  assert(ipo::parseShellyLocator("shelly:192.168.1.20:2", code));
  assert(ipo::parseShellyLocator("shelly:192.168.1.20:3", second) && second != code);
  auto root = parse(fixture);
  auto* rows = member(root.get(), "devices");
  unsigned changed = 0U;
  for (int i = 0; i < cJSON_GetArraySize(rows); ++i) {
    auto* row = cJSON_GetArrayItem(rows, i);
    auto* driver = member(row, "driver");
    if (std::string(driver->valuestring) != "rf433.binary_socket" || changed >= 2U)
      continue;
    assert(cJSON_SetValuestring(driver, "shelly.switch_meter"));
    assert(cJSON_SetValuestring(member(row, "locator"),
                                changed == 0U ? "shelly:192.168.1.20:2" : "shelly:192.168.1.20:3"));
    ++changed;
  }
  assert(changed == 2U);
  const auto migrated = compileTree(root.get());
  assert(migrated.valid());
  // Software compilation is not physical activation.
  assert(decodeTree(root.get()).status == profile::IpoJsonStatus::Ok);
  const auto compiled = profile::compileNeutralProfile(migrated.profile);
  assert(compiled.valid() && compiled.output_plan.count == 3U);
  class NoSend final : public out::OutputTransport {
    out::TxResult send(const out::OutputCommand&) noexcept override {
      assert(false && "profile preparation must not issue transport requests");
      return {};
    }
  } adapter;
  out::ConfiguredOutputEquipment::Bindings bindings{};
  for (std::size_t i = 0; i < compiled.output_plan.count; ++i) {
    const auto& e = compiled.output_plan.entries[i];
    bindings[i] = {e.driver, e.physical_locator, static_cast<out::OutputEndpointId>(100U + i),
                   static_cast<out::OutputEndpointId>(200U + i), &adapter};
  }
  out::ConfiguredOutputEquipment equipment(compiled.profile.inventory, bindings,
                                           compiled.output_plan.count);
  assert(equipment.valid());
  rt::ShellyReadOnlyTargets identities{};
  identities.count = 2U;
  identities.locations[0] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 4, 3, true}};
  identities.locations[1] = {{192, 168, 1, 20}, {{2, 1, 2, 3, 4, 5}, 4, 2, true}};
  rt::ShellyCommissioningConfig config{};
  using Status = profile::ShellyProfileBindingStatus;
  assert(profile::projectShellyProfileBindings(equipment, identities, config) == Status::Ok);
  assert(config.valid() && config.targets.count == 2U);
  for (std::size_t i = 0; i < config.targets.count; ++i) {
    const auto* route = equipment.configured(config.endpoints[i]);
    assert(route && route->driver == ipo::Driver::ShellySwitchMeter);
    assert(ipo::decodeShellyLocator(route->physical_locator, location));
    assert(location.component == config.targets.locations[i].channel.component);
    assert(config.endpoints[i] >= 100U && config.endpoints[i] < 103U);
  }
  // Prepare the actual neutral equipment from existing qualified identities,
  // not from a role-indexed binding manufactured by the draft.
  rt::ShellyCommissioningConfig provisioned{};
  provisioned.targets = identities;
  provisioned.endpoints[0] = 50U;
  provisioned.endpoints[1] = 51U;
  assert(provisioned.valid());
  out::ConfiguredOutputEquipment::Bindings rf_catalog{};
  std::size_t rf_count = 0U;
  for (std::size_t i = 0U; i < compiled.output_plan.count; ++i) {
    const auto& e = compiled.output_plan.entries[i];
    if (e.driver == ipo::Driver::Rf433BinarySocket)
      rf_catalog[rf_count++] = {e.driver, e.physical_locator, 1U, 1U, &adapter};
  }
  assert(rf_count == 1U);
  profile::RfOutputCatalog rf;
  assert(rf.bind(rf_catalog, rf_count, true));
  const auto& registered = rf.selection();
  assert(registered.count == rf_count && rf.ready(registered.bindings[0]));
  auto wrong = registered.bindings[0];
  ++wrong.endpoint;
  assert(!rf.ready(wrong));
  profile::RfOutputCatalog unavailable;
  assert(unavailable.bind(rf_catalog, rf_count, false));
  assert(unavailable.registered(rf_catalog[0]) && !unavailable.ready(rf_catalog[0]));
  profile::AsyncOnlyOutputRoute async_route;
  using Equipment = profile::RuntimeEquipmentStatus;
  auto prepared = profile::prepareRuntimeEquipment(compiled.profile, rf_catalog, rf_count,
                                                   provisioned, async_route);
  assert(prepared.valid() && prepared.shelly.targets.count == 2U);
  assert(prepared.equipment->policy().count == compiled.output_plan.count);
  for (std::size_t i = 0; i < compiled.output_plan.count; ++i) {
    const auto& expected = compiled.output_plan.entries[i];
    const auto ep = prepared.equipment->policy().endpoints[i].endpoint;
    const auto* actual = prepared.equipment->configured(ep);
    assert(actual && actual->physical_locator == expected.physical_locator &&
           actual->role == expected.role && actual->driver == expected.driver);
  }
  for (std::size_t i = 0U; i < prepared.shelly.targets.count; ++i) {
    const auto endpoint = prepared.shelly.endpoints[i];
    const auto* route = prepared.equipment->route(endpoint);
    assert(route && route->adapter == &async_route);
    assert(ipo::decodeShellyLocator(route->locator, location));
    assert(endpoint == (location.component == 3U ? 50U : 51U));
    out::ConfiguredOutputTransport sync(*prepared.equipment);
    out::OutputCommand command{};
    command.endpoint = endpoint;
    command.state = out::BinaryOutputState::On;
    assert(sync.send(command).status == out::TransportStatus::NotAttempted);
  }
  auto empty = compiled.profile;
  empty.inventory.actuators = {};
  empty.inventory.actuator_count = 0U;
  const auto sensor_only = profile::prepareRuntimeEquipment(empty, {}, 0U, {}, async_route);
  assert(sensor_only.valid() && sensor_only.equipment->policy().configured_empty &&
         sensor_only.equipment->policy().count == 0U && sensor_only.shelly.targets.count == 0U);
  assert(!sensor_only.equipment->route(1U) && !sensor_only.equipment->capabilities().exhaust_fan);
  // Draft actuator reorder/role reassignment cannot alter physical identity.
  auto reordered = compiled.profile;
  std::swap(reordered.inventory.actuators[0], reordered.inventory.actuators[1]);
  std::swap(reordered.inventory.actuators[0].role, reordered.inventory.actuators[2].role);
  auto after =
      profile::prepareRuntimeEquipment(reordered, rf_catalog, rf_count, provisioned, async_route);
  assert(after.valid());
  for (const auto endpoint : {50U, 51U})
    assert(after.equipment->route(endpoint)->locator ==
           prepared.equipment->route(endpoint)->locator);
  auto denied = provisioned;
  denied.targets.locations[0].channel.actuator = false;
  assert(
      profile::prepareRuntimeEquipment(compiled.profile, rf_catalog, rf_count, denied, async_route)
          .status == Equipment::MeterOnly);
  denied = provisioned;
  denied.targets.count = 1U;
  assert(
      profile::prepareRuntimeEquipment(compiled.profile, rf_catalog, rf_count, denied, async_route)
          .status == Equipment::MissingAdapter);
  denied = provisioned;
  denied.endpoints[0] = 1U;
  assert(
      profile::prepareRuntimeEquipment(compiled.profile, rf_catalog, rf_count, denied, async_route)
          .status == Equipment::InvalidCatalog);
  assert(
      profile::prepareRuntimeEquipment(compiled.profile, rf_catalog, 0U, provisioned, async_route)
          .status == Equipment::MissingAdapter);
  auto meter_only = identities;
  meter_only.locations[0].channel.actuator = false;
  assert(profile::projectShellyProfileBindings(equipment, meter_only, config) ==
             Status::MeterOnly &&
         config.targets.count == 0U);
  identities.count = 1U;
  assert(profile::projectShellyProfileBindings(equipment, identities, config) ==
             Status::MissingIdentity &&
         config.targets.count == 0U);
  // Configured device identities are separate from draft addresses.
  assert(profile::projectShellyProfileBindings(equipment, {}, config) == Status::MissingIdentity &&
         config.targets.count == 0U);
  std::puts("SHELLY_NEUTRAL_JSON_AND_EQUIPMENT_BINDING_PASS_NO_ACTIVATION");
}

void testProfileVerticalHost(const profile::DurableIpoProfile& decoded);

int main(int argc, char** argv) {
  assert(argc == 2);
  std::ifstream input(argv[1]);
  assert(input);
  const std::string fixture((std::istreambuf_iterator<char>(input)), {});
  testResourceBudget(fixture);
  testNeutralCompilation(fixture);
  {
    auto root = parse(fixture);
    auto* rows = member(root.get(), "devices");
    cJSON* first = nullptr;
    for (int i = 0; i < cJSON_GetArraySize(rows); ++i) {
      auto* d = cJSON_GetArrayItem(rows, i);
      if (std::string(member(d, "driver")->valuestring) == "rf433.binary_socket") {
        first = d;
        break;
      }
    }
    assert(first);
    assert(cJSON_SetValuestring(member(first, "locator"), "rf433:12345:54321:2:16:560:10"));
    auto candidate = compileTree(root.get());
    assert(candidate.valid());
    profile::DurableIpoProfile saved{}, restored{};
    profile::EncodedIpoProfile bytes{};
    assert(profile::makeNeutralDraftRecord(candidate.profile, 7U, saved));
    assert(profile::encodeIpoProfile(saved, bytes) == profile::IpoProfileCodecStatus::Ok);
    assert(profile::decodeIpoProfile(bytes.bytes.data(), bytes.size, restored) ==
           profile::IpoProfileCodecStatus::Ok);
    assert(profile::sameNeutralInventory(saved.graph, restored.graph));
    for (const char* bad :
         {"rf433:12345:12345:2:16:560:10", "rf433:65536:1:2:16:560:10", "rf433:1:2:256:16:560:10",
          "rf433:1:2:2:16:560:0", "rf433:01:2:2:16:560:10"}) {
      assert(cJSON_SetValuestring(member(first, "locator"), bad));
      assertRejected(decodeTree(root.get()));
    }
  }
  testShellyProfileBindings(fixture);
  profile::NeutralCompilation compiled{};
  const auto decoded =
      profile::decodeIpoDeviceProfileJson(fixture.data(), fixture.size(), 1U, &compiled);
  assert(decoded.status == profile::IpoJsonStatus::Ok && compiled.valid());
  assert(decoded.profile.graph.actuator_count == 3U);
  assert(decoded.profile.graph.signal_count == 6U);
  assert(!decoded.profile.schedule.day.co2_enabled);
  assert(!decoded.profile.schedule.night.co2_enabled);
  assert(!ipo::assessCrowPanelReference(decoded.profile.graph).apply_authorized);
  profile::EncodedIpoProfile wire{};
  assert(profile::encodeIpoProfile(decoded.profile, wire) ==
         profile::IpoProfileCodecStatus::InvalidGraph);
  profile::DurableIpoProfile record{}, roundtrip{};
  assert(profile::makeNeutralDraftRecord(compiled.profile, 1U, record));
  assert(profile::encodeIpoProfile(record, wire) == profile::IpoProfileCodecStatus::Ok);
  assert(wire.bytes[4] == 3U);
  assert(profile::decodeIpoProfile(wire.bytes.data(), wire.size, roundtrip) ==
         profile::IpoProfileCodecStatus::Ok);
  profile::NeutralClimateProfile restored{};
  assert(profile::restoreNeutralDraft(roundtrip, restored));
  assert(profile::sameNeutralInventory(restored.inventory, compiled.profile.inventory));
  assert(restored.temperature_enabled == compiled.profile.temperature_enabled &&
         restored.humidity_enabled == compiled.profile.humidity_enabled);
  profile::EncodedIpoProfile again{};
  assert(profile::encodeIpoProfile(roundtrip, again) == profile::IpoProfileCodecStatus::Ok);
  assert(wire.size == again.size && wire.bytes == again.bytes);

  auto root = parse(fixture);
  auto* targets = member(member(root.get(), "control"), "targets");
  auto* day = member(targets, "day");
  auto* night = member(targets, "night");
  assert(cJSON_AddBoolToObject(day, "co2_enabled", true));
  assert(cJSON_AddNumberToObject(day, "co2_ppm", 900));
  assert(cJSON_AddBoolToObject(night, "co2_enabled", false));
  assert(cJSON_AddNumberToObject(night, "co2_ppm", 0));
  const auto withCo2 = decodeTree(root.get());
  assert(withCo2.status == profile::IpoJsonStatus::Ok && withCo2.profile.schedule.day.co2_enabled);
  assert(withCo2.profile.schedule.day.co2_ppm == 900.0F);
  assert(!withCo2.profile.schedule.night.co2_enabled);
  testProfileVerticalHost(withCo2.profile);
  assert(cJSON_ReplaceItemInObjectCaseSensitive(day, "co2_ppm", cJSON_CreateNumber(1800)));
  assertRejected(decodeTree(root.get()));

  root = parse(fixture);
  auto* devices = member(root.get(), "devices");
  auto* extra = cJSON_Parse(
      R"({"id":"meter_1","label":"Meter","driver":"shelly.meter","locator":"shelly:meter_1","enabled":false})");
  assert(extra && cJSON_AddItemToArray(devices, extra));
  assertRejected(decodeTree(root.get()));

  root = parse(fixture);
  {
    auto* rows = member(root.get(), "devices");
    auto* first = member(cJSON_GetArrayItem(rows, 0), "id");
    auto* second = member(cJSON_GetArrayItem(rows, 1), "id");
    assert(cJSON_SetValuestring(second, first->valuestring));
    assertRejected(decodeTree(root.get()));
  }

  root = parse(fixture);
  auto* signals = member(root.get(), "signals");
  auto* temperature = cJSON_GetArrayItem(signals, 0);
  auto* fallback = cJSON_Parse(R"({"device_id":"scd41","channel":"temperature_c"})");
  assert(fallback && cJSON_AddItemToArray(member(temperature, "sources"), fallback));
  assert(compileTree(root.get()).valid());
  assert(decodeTree(root.get()).status == profile::IpoJsonStatus::Ok);

  root = parse(fixture);
  cJSON_DeleteItemFromArray(member(root.get(), "actuators"), 0);
  assertRejected(decodeTree(root.get()));
  assertRejected(decode(fixture + " garbage"));
  assertRejected(decode(std::string(profile::kMaximumIpoProfileJsonBytes + 1U, ' ')));
  assertRejected(
      decode(std::string("{\"kind\":\"duplicate\",") + fixture.substr(fixture.find('{') + 1U)));
}
