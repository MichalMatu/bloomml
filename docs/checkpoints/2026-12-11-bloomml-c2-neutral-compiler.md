# C2 — neutral role/capability compiler (2026-12-11)

Execution status: CLOSED_SCOPED (offline qualification); coordinator review
and publication approval pending. No C3 work begun. Source base
`256be11aa0b9e5b08908004b52a7f095edbceb53`; all C2 product changes and this checkpoint remain local.
78 pre-existing UX paths retained byte-for-byte; no staging, commit, push,
flash, hardware commands, ML Active override or new product branch.

## Implementation and reuse

- `lib/ipo_profile/src/IpoGraph.h`: bounded Inventory shares the existing
  device, signal and actuator tables with legacy Graph. Structural validation
  is separate from the legacy process/link and required CO2-safety validation.
- `IpoOutputPlan.h`, `IpoSignalSelector.h`, `IpoInputReadingRegistry.h`:
  reuse the existing role plan and selector for Inventory, retain legacy Graph
  validation, source priorities, fallback, age and rejection evidence.
- `ConfiguredOutputEquipment.h`: consume the inventory via existing OutputPlan
  and injected adapter bindings; preserve endpoint, dwell and lifecycle semantics.
- `RuntimeScheduleProfile.h`: shared day/night settings and projection,
  retain legacy availability flags on the legacy type.
- `NeutralClimateProfile.h`: compile inventory plus independent T, RH-or-VPD,
  and day/night CO2 targets into a bounded snapshot and output plan. Zero or
  incomplete inventories are valid drafts. Duplicate same-role sources,
  priorities, invalid inventory and unsupported equipment are rejected.
  Only caller-provided equipment capabilities intersected with configured roles
  reach the existing controller. Structural role presence is not an ACK.
- `NeutralClimateProjection.h`: project selected inside/outside observations,
  age, validity, goal and capability masks into the existing ClimateInputSnapshot.
  Keep selector provenance/rejection evidence, do not synthesize measurements;
  reject registry from an unrelated compiled inventory.
- `IpoProfileJsonDecode.{h,cpp}`: shared strict legacy parser, separate
  offline migration result from existing board storage admission. Existing
  legacy schema and wire codec unchanged. Migration preserves generation,
  numeric device/actuator identity, source ordering, schedule, targets, dwell
  and safety compatibility. Reject missing compatible edges, duplicate
  processes, conflicting goal/availability declarations and unsupported
  process/role combinations. Exact original JSON/wire must be retained for
  labels, original identifiers, export and rollback; neutral compilation is
  not a replacement persistent format. Legacy JSON locator and board vocabulary
  intentionally remain the existing supported subset.
- `test/lab/IpoScenarioAdapters.h`, `test/test_ipo_json_decode/vertical_host.cpp`:
  host profile integration consumes neutral selection/projection and configured
  equipment through the existing ClimateApplication, ClimateRuntimeController,
  OutputSupervisor and independent LampSafety; no additional decision owner.
- `test/test_ipo_profile/{test_main.cpp,neutral_profile_cases.h}` and
  `test/test_ipo_json_decode/{test_main.cpp,neutral_matrix.h}`:
  targeted migration, invalid/partial inventory, freshness, endpoint and
  subset coverage.

## Qualified evidence

- Preflight 4/4: exact remote/local HEAD, no staged changes, all 78 UX hashes.
- Core 4/4, focused IPO/activation/NVS 3/3. Integration 4/4, including actual
  cJSON decoder and host controller path.
- Matrix: 128 binary-role subsets x 4 sensor subsets x 8 goal masks x
  2 humidity modes = 8192 deterministic cases PASS through the existing
  controller and projected capabilities. Includes zero inputs and outputs.
  No transport is called by the matrix. Targeted stale/invalid/unavailable,
  duplicate-source, ambiguous-frame and wrong-inventory assertions PASS.
- Initial matrix failed a test oracle: RequiredSensorUnusable is emitted only
  when a nonzero arbitrated request is blocked. Corrected oracle to assert all
  safe outputs OFF and exact intervention semantics, without changing Safety.
- Mint v2 legacy wire re-encode byte-identical; exact board admission and
  apply_authorized=false retained. Partial JSON migrates offline but cannot
  enter existing board storage admission; missing links rejected. M06 nominal,
  fault, thermal, dwell, Rule/Shadow parity and unknown physical state fixtures
  PASS. No false execution acknowledgement.
- Final regression 7/7 stages: 81/81 CTest host + 9/9 display/Clay, 92/92
  Python, five architecture guards, CrowPanel ESP32-S3 build PASS (binary
  0xd6cc0 bytes; 79% app-partition free; existing ESP-IDF GCC/pedantic
  warnings). Build is not physical qualification or a deployment.
- 78 UX hashes unchanged after regression; HEAD unchanged, index empty.

Terminal evidence (agent-control):
- [preflight](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-c2-preflight-inventory-20261211-v1.json)
- [core](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-c2-neutral-core-20261211-v1.json)
- [integration](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-c2-integration-20261211-v1.json)
- [initial matrix failure](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-c2-subset-matrix-20261211-v1.json)
- [corrected matrix and full regression](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/la-bloomml-c2-matrix-fix-regression-20261211-v1.json)

## Scope limits and decision

C2 offline compiler, migration and host integration are qualified. Neutral
format is not an admitted native durable profile or a replacement for v2
export; existing exact Mint board admission and active runtime path are
unchanged. No broader JSON driver locator support, PWM, irrigation or
circulation qualification. No configurable objective weights or new ML
feature/model contract selected by C2; C3 owns joint objective/adaptive
dynamics and evidence. T-only without RH remains diagnostic intent under
required-sensor Safety. Rule authoritative; ML Shadow only, legacy model
44/6 and optional-goal ML limitations unchanged. No native timing/RAM/stack
or closed-loop physical qualification claimed from the build. H1 PARTIAL,
H2/H3 NOT ADMITTED, IPO activation CLOSED; native NVS operator-owned.
C3 requires a separate coordinator assignment. Publish only after explicit
coordinator approval; isolate C2 changes from UX and run applicable
publication gate. No further work in this execution slice.
