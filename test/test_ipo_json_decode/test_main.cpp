#include "climate/runtime/profile/IpoProfileJsonDecode.h"
#include <cJSON.h>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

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
  assert(!result.admitted && result.status != profile::IpoJsonStatus::Ok);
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
    assert(result.status == profile::IpoJsonStatus::ResourceLimit && !result.admitted);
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
  assert(decode(fixture).admitted);
  assert(fixture.size() <= profile::kMaximumIpoProfileJsonBytes);
  assert(decode(fixture + std::string(profile::kMaximumIpoProfileJsonBytes - fixture.size(), ' '))
             .admitted);
  {
    auto root = parse(fixture);
    auto* label = member(cJSON_GetArrayItem(member(root.get(), "devices"), 0), "label");
    assert(cJSON_SetValuestring(label, "escaped \" quote \\ [ { , ] }"));
    assert(decodeTree(root.get()).admitted);
  }
  cJSON_InitHooks(nullptr);
}

static profile::NeutralJsonMigration migrateTree(cJSON* root) {
  char* bytes = cJSON_PrintUnformatted(root);
  assert(bytes);
  const std::string json(bytes);
  cJSON_free(bytes);
  return profile::migrateLegacyIpoDeviceProfileJson(json.data(), json.size(), 1U);
}

static void testNeutralMigration(const std::string& fixture) {
  const auto original =
      profile::migrateLegacyIpoDeviceProfileJson(fixture.data(), fixture.size(), 1U);
  assert(original.valid());
  auto root = parse(fixture);
  // A v2 profile may intentionally retain T-only and exhaust with no lamp
  // or humidifier. The exact board decoder still must refuse that draft.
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
  const auto migrated = migrateTree(root.get());
  assert(migrated.valid());
  assert(migrated.migration.profile.temperature_enabled);
  assert(!migrated.migration.profile.humidity_enabled);
  assert(migrated.migration.profile.inventory.signal_count == 1U);
  assert(migrated.migration.profile.inventory.actuator_count == 1U);
  assertRejected(decodeTree(root.get()));
  cJSON_DeleteItemFromArray(member(root.get(), "links"), 1);
  const auto missingSafety = migrateTree(root.get());
  assert(!missingSafety.valid());
  assert(missingSafety.migration.status == profile::NeutralProfileStatus::AmbiguousRoute);
  root = parse(fixture);
  cJSON_DeleteItemFromArray(member(root.get(), "links"), 0);
  assert(!migrateTree(root.get()).valid());
  assertRejected(decodeTree(root.get()));
}

void testProfileVerticalHost(const profile::DurableIpoProfile& decoded);

int main(int argc, char** argv) {
  assert(argc == 2);
  std::ifstream input(argv[1]);
  assert(input);
  const std::string fixture((std::istreambuf_iterator<char>(input)), {});
  testResourceBudget(fixture);
  testNeutralMigration(fixture);
  const auto decoded = decode(fixture);
  assert(decoded.admitted && decoded.status == profile::IpoJsonStatus::Ok);
  assert(decoded.profile.graph.actuator_count == 3U);
  assert(decoded.profile.graph.signal_count == 6U);
  assert(!decoded.profile.schedule.day.co2_enabled);
  assert(!decoded.profile.schedule.night.co2_enabled);
  assert(!ipo::assessCrowPanelReference(decoded.profile.graph).apply_authorized);
  profile::EncodedIpoProfile wire{};
  assert(profile::encodeIpoProfile(decoded.profile, wire) == profile::IpoProfileCodecStatus::Ok);
  profile::DurableIpoProfile roundtrip{};
  assert(profile::decodeIpoProfile(wire.bytes.data(), wire.size, roundtrip) ==
         profile::IpoProfileCodecStatus::Ok);

  auto root = parse(fixture);
  auto* targets = member(member(root.get(), "control"), "targets");
  auto* day = member(targets, "day");
  auto* night = member(targets, "night");
  assert(cJSON_AddBoolToObject(day, "co2_enabled", true));
  assert(cJSON_AddNumberToObject(day, "co2_ppm", 900));
  assert(cJSON_AddBoolToObject(night, "co2_enabled", false));
  assert(cJSON_AddNumberToObject(night, "co2_ppm", 0));
  const auto withCo2 = decodeTree(root.get());
  assert(withCo2.admitted && withCo2.profile.schedule.day.co2_enabled);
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
  const auto incompatible = decodeTree(root.get());
  assertRejected(incompatible);
  assert(incompatible.status == profile::IpoJsonStatus::UnsupportedBoard);

  root = parse(fixture);
  cJSON_DeleteItemFromArray(member(root.get(), "actuators"), 0);
  assertRejected(decodeTree(root.get()));
  assertRejected(decode(fixture + " garbage"));
  assertRejected(decode(std::string(profile::kMaximumIpoProfileJsonBytes + 1U, ' ')));
  assertRejected(
      decode(std::string("{\"kind\":\"duplicate\",") + fixture.substr(fixture.find('{') + 1U)));
}
