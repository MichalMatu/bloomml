# Model pipeline

Status: ML-first pipeline with historical model evidence. [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) defines target; deployed Rule/Shadow unchanged.

## Production climate-v6 ML contract

The current climate-v6 research-capable core uses 44 ordered inputs and 6 climate outputs with a bounded `44 -> 32 -> 32 -> 6` MLP candidate path.

Outputs:

- heater;
- cooler;
- exhaust fan;
- humidifier;
- dehumidifier;
- CO2 doser.

Effective actuator-state estimates are advanced from the safe/applied semantic action, never from raw ML requests.

## Frozen research decisions

Detailed metrics are in `ML_DECISION_REPORT.md`.

- Sequence Teacher: keep for new climate labels.
- Effective actuator observability: keep.
- Residual ML policy: rejected on available evidence.
- Generic deterministic CO2/exhaust coupling candidate: rejected on available evidence.
- One bounded Sequence-Teacher DAgger iteration improved the prior ML candidate but failed switching/Rule comparison gates; no second iteration and no publication.

Do not restart broad training from the same synthetic assumptions without a new hypothesis or real/calibrated data.

## Production authority

`ClimateRulePolicy` remains authoritative. ML is shadow/research-only until a separate acceptance and hardware qualification explicitly changes that policy.

Safety remains authoritative regardless of policy mode.

## ML implementation reference (not a separate plan)

Follow the single [product roadmap](PROJECT_ROADMAP.md); reuse encoder, masks, inference, physics, replay, calibration and baselines only for concrete joint controller needs.
Audit optional goals/subsets. Develop compact installation dynamics learner and
joint decision candidate. Fixed lag and trend estimators are not learned
equipment response. Validate time, identity and actual execution evidence.
Local pilot before Kaggle; predeclare independent splits and acceptance.
Compare prediction, coupled tracking, feasibility, energy/proxy, switching,
faults and worst cases against Rule and fixed ML. Export versioned compact
artifact, hashes/schema, verify Python/C++ parity and actual ESP32 resource/
deadline margins. Local bounded learning/persistence, recovery and profile
invalidation mandatory and missing. Model, adaptation and hardware gates
separate. No cloud dependency. See [Kaggle](simulator/KAGGLE_EXECUTION.md).

### Library and learning choice

See [technical audit](AUDIT_STATUS.md) for existing native FP32 provider,
emlearn legacy distinction, ESP-DSP/ESP-DL/esp-nn/TFLM and convex MPC solver
fit and current hardware budget. Reuse trained baselines and calibration,
do not migrate for library name alone. Explicit goal masks and sample/execution
time integrity before training; local bounded learner and validated persistent
state required. Optional Quick Learning must not be required for setup.
Separate offline training, inference, and installation adaptation; evaluate
closed loop, not just prediction loss.

Learning quality gates: evidence-based uncertainty, drift/readaptation, chronological validation, comparison to last-known-good, existing simulator/replay as Digital Twin, and measured native resource performance. See ML_FIRST_CONTRACT.md.

## Separate v4 simulator toolchain

Some `tools/ml` modules still use the older `schemas/environment-controller.json` v4 contract with 128 features / 15 outputs. That broad pot/simulator contract is documented in `DATA_CONTRACT.md` and `docs/simulator/` and must not be confused with this production climate-v6 surface.

Closed-loop behavior remains the primary model gate. Offline MAE/F1 alone does not qualify a controller.
