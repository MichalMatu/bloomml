# C1 — offline partial inventory qualification (2026-12-11)

Status: C1 CLOSED_SCOPED — coordinator accepted 2026-12-11. Publication requires complete, unskipped pre-push PASS on the isolated C0/C1 candidate.
Base main: 9be97900a6ff6b79b2fd9f74548faf7b93cda004.
Unpublished local C1 diff: SHA256 16ca727287081e00f202722024a5dc387208bf8dee78f3c84532cd7f9773a7c9 (git diff -- lib src test tests tools/ml schemas).
All 99 preexisting worktree entries retained; C1 adds 29 code/test/schema paths. No product commit, push, staging, firmware flash, physical action, Kaggle training, new controller, UX change or C2 work.

## Acceptance results

- Encoder: PASS for legacy 44/6 representation, validity/freshness, substitution and explicit rejection of unrepresentable disabled T/RH goals. Optional-goal model encoding and model quality NOT QUALIFIED; no silent feature contract change.
- Feasibility diagnostics: scoped PASS. Disabled, invalid/unusable, unmet, no equipment, no usable route, constrained, conditional and uncertain ventilation distinguished; Rule and evaluated Shadow diagnostics separate. No claim of physical effect.
- Decision quality: deterministic intent, arbitration and existing safe fallback regression PASS. Six new cross-language cases, plus existing 2560-case M05 matrix and additional partial inventory cases. T-only without RH can form justified intent, but unchanged required-sensor Safety returns OFF. T/RH with one output remains bounded and directional, not a proven joint closed-loop optimizer. Partial-goal ML and adaptive control quality NOT QUALIFIED; retain existing negative ML evidence.
- Time: actual monotonic cycle elapsed evidence and repeated-sample test PASS. Legacy estimator nominal timestep remains unchanged; no claim of adaptive time-aligned learning.
- Legacy v1 replay retains all 12 compatible cases. Six partial-goal cases remain in cross-language parity; new trace schema needed for partial-goal replay. Legacy teacher/sequence teacher/benchmark reject unsupported goal selections.
- No relaxation of hardware/profile admission, existing Safety, ML authority, or output ownership.

## Evidence (agent-control/.agent/results)

- la-bloomml-c1-preflight-20261211-v1: 5/5 PASS; local docs authoritative.
- la-bloomml-c1-source-inventory-20261211-v1: 5/5 PASS.
- la-bloomml-c1-optional-goals-20261211-v1: 3/3 PASS.
- la-bloomml-c1-partial-intents-parity-20261211-v1: 3/3 PASS; 26 Python.
- la-bloomml-c1-diagnostics-evidence-20261211-v1: 3/3 PASS.
- la-bloomml-c1-cross-language-subsets-20261211-v1: 4/4 PASS; 64 Python.
- la-bloomml-c1-final-regression-20261211-v1: architecture 5/5 PASS; IDF activation initially blocked by absent Python 3.12 environment.
- la-bloomml-c1-regression-recovery-20261211-v1: real cJSON host CTest 81/81 PASS; display/Clay 9/9 PASS; 89/92 Python (legacy replay boundary).
- la-bloomml-c1-replay-boundary-build-20261211-v1: 4/4 PASS; 92/92 targeted Python, existing 12 replay records preserved, CrowPanel ESP32-S3 build PASS (0xd6bd0 bytes, 79% partition free), using installed IDF Python 3.13; SDK pedantic warnings. No install or flash.

## C1 modified source/test/schema files

- lib/environment_control/src/climate/ClimateFeatureEncoder.cpp
- lib/environment_control/src/climate/ClimatePolicy.cpp
- lib/environment_control/src/climate/ClimatePolicyTypes.h
- lib/environment_control/src/climate/ClimateProcess.h
- lib/environment_control/src/climate/ClimateRuntimeController.cpp
- lib/environment_control/src/climate/ClimateRuntimeController.h
- lib/environment_control/src/climate/ClimateTypes.h
- schemas/native-status.v1.draft.schema.json
- src/climate/ClimateV6FakeRuntime.cpp
- src/climate/runtime/admin/StatusCycleJson.h
- src/climate/runtime/telemetry/TelemetryReporter.cpp
- test/test_climate_runtime_parity/test_main.cpp
- test/test_climate_v6/test_main.cpp
- test/test_native_admin_cycle_json/test_main.cpp
- tests/fixtures/climate_runtime_parity_generated.h
- tests/test_climate_replay_fixture.py
- tests/test_climate_runtime.py
- tests/test_climate_runtime_parity.py
- tests/test_climate_sequence_teacher.py
- tests/test_climate_teacher.py
- tests/test_native_status_schema.py
- tools/ml/climate_benchmark.py
- tools/ml/climate_input.py
- tools/ml/climate_policy.py
- tools/ml/climate_runtime.py
- tools/ml/climate_sequence_teacher.py
- tools/ml/climate_teacher.py
- tools/ml/generate_climate_replay_fixture.py
- tools/ml/generate_climate_runtime_parity.py

## Coordinator handoff

Coordinator accepted the scoped C1 evidence and authorized publication only after the full pre-push gate. C2 is not started; follow NEXT_CHAT.md in a new execution chat. Remaining qualification: action-specific Safety prerequisites for safe operation with T-only, representable optional-goal model/trace and qualified joint objective/decision quality, actual elapsed/execution alignment for adaptation. Hardware and ML authority remain closed. This report does not imply full C1 product qualification.
