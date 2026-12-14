# BloomML — ML-first product architecture and acceptance contract

Date: 2026-12-11. Operator-approved product direction. This document fixes the target
architecture; it does not change deployed authority, hardware admission or claim that
the existing model is qualified. Current owner-authorized C4 includes only functional native Targets, live decision/output evidence and existing SD history integration; broader UX and ML qualification remain separate.
Current status and historical receipts remain authoritative for evidence, not for
redefining the product goal.

## Product invariant

One configurable climate controller, from one supported thermometer (or T/RH sensor)
and one supported actuator to any supported subset and the full qualified inventory.
The operator declares semantic sensor roles, actuator functions and desired goals,
not per-goal automations or arbitrary process-to-device wiring. The controller jointly
optimizes all measurable, controllable goals using the available equipment. Changing
the inventory must not require a separate algorithm or a special UI workflow.
No claim of reaching an infeasible goal. Distinguish structural compatibility,
configured availability, freshness, physical admission and model quality.

Input (semantic measurements with provenance, validity, age, optional backups)
+ Targets (day/night setpoints and schedule; RH or VPD, not two competing humidity
goals; optional CO2 target; explicitly declared priorities/weights)
+ Output (semantic capabilities, verified endpoints, constraints, state evidence)
-> existing ClimateProcess / ClimateRuntimeController, joint ML proposal
-> deterministic policy constraints and Rule fallback
-> independent Safety + existing OutputSupervisor, sole output owner
-> applied/execution evidence and state estimator -> next decision.

ML is the intended primary climate decision policy after qualification. Rule is
the deterministic comparison and fallback, not an independent competing optimizer.
Hard interlocks, thermal/CO2 protections, dwell, lifecycle, fault locks and output
ownership remain authoritative and independent. Schedule constraints are not
learned commands; light/irrigation/circulation beyond the current climate contract
must not be claimed supported by a six-output model. A future capability can be
added through a qualified typed extension, not a second control engine.

## Partial inventory and feasibility

- T only + exhaust: temperature is measurable; humidity/VPD/CO2 unknown. Ventilation
  is conditional on environmental exchange; no guarantee it cools. Never substitute
  a fabricated physical reading or claim missing goals are achieved.
- T/RH + exhaust: one joint action for coupled temperature and humidity; if goals
  conflict, report compromise and the unavailable means of independent correction.
  Outside T/RH missing means uncertain exchange direction, not zero or proof of effect.
- T/RH + heater or humidifier: one-sided authority, no imaginary cooling/drying.
- T/RH + exhaust + humidifier, optionally outside sensor and CO2 sensor: use the same
  decision owner, exploit coupled effects without simultaneous opposing demands.
- CO2 target without a qualified sensor or dosing equipment: explain inability;
  no inferred concentration and no dosing based on missing data. No CO2 dosing
  without required independent protections. Other safety rules remain enforced.
- Empty inputs/outputs, stale/invalid/nonfinite measurements, lost source or endpoint,
  changing capabilities, inference failure or out-of-domain features: explicit
  degraded/monitoring/fallback status; only safely justified actions under the
  existing independent safety contract. No automatic physical admission from
  this design or from absence of a sensor.
- Full supported equipment: same semantic interface and joint objective. A missing
  optional component is not a globally invalid product configuration, but safety-
  critical prerequisites are mandatory for the affected action. Model qualification
  must cover the subset before it receives authority.
- Binary relay levels are requested duty/intent, not analog power or measured relay
  state. Preserve minimum on/off times and observed execution truth.

For every requested goal expose measured value/quality, target, applicable capability,
and reason for unmet/unobservable/conditional/constrained goal. Reuse
ClimateGoalDiagnostics; distinguish requested, safe, resolved, attempted and observed
output. Explicit optimization tradeoffs are evaluated together, not via a maximum
of independent per-goal proposals. Energy optimization requires calibrated/measured
power or a clearly labeled proxy; switching and equipment lag must be modeled.
Installation-specific adaptation is a required target capability; it is not yet qualified. Calibration, training and inference remain distinct.

## Mandatory installation-specific learning

Operator clarification, 2026-12-11: self-learning during use is a product requirement,
not merely a pretrained fixed network or a future optional feature. The operator
adds available sensors and selects Inside/Outside, chooses any subset of supported
targets, and assigns each output its actual equipment function. No manual process
links, tuning of learned coefficients or mandatory complete equipment set.

The target architecture must automatically learn the response of the installed
environment from trustworthy measurements and qualified execution evidence:
thermal/humidity dynamics, coupled effects, response delay, disturbance/ambient
conditions and equipment effectiveness, with uncertainty. Use the same joint
decision owner for cold start and mature installations. Prefer an auditable bounded
adaptive dynamics/estimation layer over unrestricted online neural-weight updates;
the exact learning algorithm is subject to offline evidence and review.
A pretrained model is a starting point, not a substitute for adaptation.

Cold start: initialize conservatively from known capabilities and validated priors,
distinguish unknown from measured, and use the qualified deterministic fallback
when confidence or evidence is insufficient. Learning passively from admitted
normal operation is the default. Do not invent output execution, treat requested
levels as measured power, or perform autonomous physical exploration solely to
collect training data. Adaptation cannot expand hardware authority, weaken Safety,
change user targets, or bypass existing action constraints.

Learned installation state must have versioned provenance, bounded uncertainty,
profile/endpoint identity, persistence and recovery semantics, validation before
use, rollback to a last-known-good state, and invalidation/requalification of
affected estimates when equipment or source identity changes. Not enough evidence
means learning/limited capability, not a false claim of convergence. Preserve
qualified knowledge across restart and do not silently transfer learned effects
to different equipment. Keep calibration, training and inference distinguishable.

Acceptance: with hardware-free synthetic/calibrated and later independently
validated real replay, compare cold-start to adapted predictions and joint
control performance; test partial and complete inventories, disturbance changes,
missing sensors, stale measurements, unavailable actuators, uncertain execution,
no data, persistence/reload, invalid state and profile changes. Record objective,
uncertainty, tracking and switching metrics; demonstrate benefit without safety
regression before adoption. No guaranteed improvement from every sample.
Any future active identification experiment requires a separate qualified scope.
These are target requirements, not implemented or qualified capabilities.

### Optional Quick Learning

Operator-approved product direction, 2026-12-11. Normal Continuous Learning
remains automatic and passive during admitted operation. Quick Learning is an
optional user-started, supervised installation identification session, not a
requirement for setup or a separate controller. Its purpose is to reduce
uncertainty about the installed equipment and environment more quickly.
The user can decline or cancel it; normal qualified operation must not require it.
Scope only supported, qualified equipment and separately admitted procedures;
existing Safety, output ownership, sensor validity, dwell, lifecycle and hardware
gates always prevail. Missing evidence, faults or loss of eligibility stop the
session safely. CO2 dosing is not part of an initial calibration scope.
Validate the resulting estimates and retain provenance, confidence and a
last-known-good state before adoption. Benchmark the benefit against passive
learning in simulation/replay first, and qualify any physical identification
procedure separately. This requirement does not implement, authorize or start
physical experiments. No arbitrary neural-weight changes or automatic expansion
of actuation authority.

### Learning quality, readaptation and resource use

Operator-approved extension, 2026-12-11. These are acceptance requirements
within C3/C5, not new independent workstreams or implemented capabilities.

- **Confidence Score:** characterize uncertainty per learned effect and
  prediction using evidence quantity, diversity, recency, identifiability
  and held-out prediction errors. Distinguish model confidence from sensor
  validity, physical admission and achievable goals. A UI summary may
  aggregate these indicators, but must not claim calibrated probability
  unless demonstrated. Low confidence restricts trust in the learned model;
  existing qualified fallback and independent Safety prevail.
- **Automatic readaptation:** detect sustained prediction drift caused by
  seasonal conditions, plant growth or changing equipment performance.
  Use fresh trustworthy measurements and qualified execution evidence;
  distinguish drift from sensor/actuator faults. Update bounded installation
  estimates conservatively, preserve last-known-good state, invalidate
  affected knowledge on equipment identity change and validate recovery.
  No autonomous expansion of output authority or relaxation of constraints.
- **Digital Twin:** reuse the existing physics simulator, calibration,
  replay and scenario tooling as offline virtual test environment. Keep
  simulated, calibrated and empirically validated behavior distinct.
  Compare fixed ML, Rule and adaptive candidates under identical conditions.
  Use Kaggle for justified large-scale training/experiments, not runtime
  dependency. Do not build a parallel simulator without a demonstrated gap.
- **Learning progress:** track prediction errors on chronological held-out
  observations, coupled target tracking, infeasibility, switching, energy
  (measured or explicitly labeled proxy), confidence and update acceptance.
  Compare candidate against frozen baseline and last-known-good model before
  adopting updates. Report degradation and insufficient evidence honestly;
  do not reward training loss alone or guarantee continuous improvement.
  Evaluate optional Quick Learning against passive Continuous Learning in
  simulation/replay; any physical procedure requires separate qualification.
- **ESP32-S3 dual-core utilization:** profile actual integrated firmware first.
  Consider separating bounded ML/learning computation from communication only
  if measurement shows benefit. Keep existing single control/output owners,
  time-critical Safety and deadlines, bounded queues and consistent snapshots;
  no concurrent unsynchronized model mutation. Benchmark under Wi-Fi/BLE/SD/
  display load, record worst-case latency, internal heap/PSRAM, stack margins
  and missed deadlines. Preserve current memory/SDK policy and do not add
  tasks, change affinity or increase model size solely to use both cores.

C3 establishes objective, evidence, uncertainty, readaptation and validation
criteria in host simulation/replay; C5 qualifies bounded local learning,
persistence, recovery and resource performance in the admitted native scope.
C6 presents truthful confidence/progress diagnostics without expanding the
operator setup flow. No new physical authority or calibration procedure is
granted by this document.

## Reuse and convergence (observed base 9be97900a6ff6b79b2fd9f74548faf7b93cda004)

- ClimateFeatureEncoder already carries T/RH/CO2/outside validity/freshness, target
  fields, trends, previous/effective action and six actuator availability flags.
  Retain existing 44/6 contract initially and verify subset semantics and actual
  training coverage. Do not equate feature masks with demonstrated robustness.
- ClimateRuntimeController already owns joint inference, Rule comparison, projection
  and estimator reconciliation. Preserve one owner; do not enable the test-only
  allow_unqualified_ml_active gate. Stage13 is a research/Shadow candidate, not an
  admitted production model. Reuse existing model/parity/replay fixtures.
- IpoGraph has typed device/signal/output roles, legacy process links and protected
  CO2 safety. The v2 import/export migration must be lossless or reject ambiguous
  mappings. Derive normal climate routes from capabilities in the future neutral
  profile compiler; retain existing v2 semantics until a tested migration is agreed.
  Do not simply remove links, safety routes or relax the current board admission.
- IpoBoardAdmission is explicitly exact Mint-reference-only, requires 3 actuators,
  specific inputs and links. Separate portable subset validation/neutral compilation
  from physical per-board admission. A portable valid profile is not permission
  to activate. Do not modify the closed gate in the initial software work.
- Independent Safety and OutputSupervisor remain the sole physical execution path.
  Preserve actual endpoint truth and minimum dwell. No new transport authority.
- Browser profile/UX remains draft-only and unpublished. When backend contract and
  telemetry stabilize, replace manual climate-process wiring with Input / Targets /
  Output / Diagnostics. Use the existing UI and shared components. Avoid UI
  migrations before the runtime contract is ready.

## Training and deployment

ESP32-S3 owns autonomous inference, joint decisions and bounded local learning.
No runtime cloud dependency. Initial hypothesis: compact learned predictive
dynamics plus bounded joint decision search, compared with existing fixed MLP
and Rule. Bounded recursive regression is a candidate, not a selected algorithm.
Select using measured closed-loop benefit. Measure worst-case CPU/deadline,
RAM/PSRAM, flash, stack and persistence write budget in combined firmware.

Kaggle via existing Mac Local Agent/private notebooks is approved for offline
simulation, domain randomization, dynamics identification, pretraining and
closed-loop evaluation. Reuse historical dual-T4 physics evidence; verify current
access/quota/accelerators. CPU oracle and focused pilot first, predeclared
acceptance, independent train/validation/holdout by installation/scenario/time,
preserve burned seeds. Only approved sanitized, synthetic or public data; no
private logs, credentials or identities. Verify exact source/data/model hashes,
schema, goal/capability masks and Python/C++ parity. Offline training complements,
never replaces, on-device learning. See [Kaggle](simulator/KAGGLE_EXECUTION.md).

### Reuse the already qualified subset foundations

- [M03 configurable inputs](checkpoints/2026-11-28-bloomml-m03-configurable-inputs.md):
  exact source 4fc585d3155bddb115d3c5e6a52123f791edaf8c; host coverage for
  SCD41-only, BLE-only without CO2, mixed sources, priority fallback,
  missing/invalid/stale data, ID substitution and shared clock. No physical
  alternate-profile apply.
- [M04 configurable outputs](checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md):
  all 128 subsets of seven MVP output roles; host 53/53 + 9/9 PASS,
  adapter/endpoint/lifecycle/dwell and execution truth; no physical
  admission of alternative equipment. Keep the existing equipment projection.
- [M05 multiparameter Rule](checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md):
  2560 deterministic decision cases = 64 climate equipment subsets x
  10 scenarios x 2 humidity modes x 2 light states; host 62/62 PASS,
  Python parity/runtime 13 PASS, CrowPanel build PASS. This is Rule software
  quality evidence, not ML model/adaptive quality or physical qualification.

C1 first compares the actual current code/test inventory to these receipts.
Do not rerun M03-M05 simply because the product direction changed. Add only
uncovered target semantics: independently enabled temperature and humidity
goals (CO2 enable already exists), shared joint objective, T-only and T/RH
with one available role, missing/disabled goals vs sensor failures,
partial inventory and ML diagnostics/model coverage. Re-run affected
existing tests after behavior changes and normal full gate before publication.
The availability masks alone are not evidence of trained/adapted decision quality.


### Implementation reuse and resource acceptance

The [2026-12-11 technical audit](AUDIT_STATUS.md) records the current
ESP32-S3 budget, existing modules and external library candidates. Prefer
official Espressif math/inference primitives when measured evidence justifies
them. No automatic dependency addition. Existing Stage13 provider remains
the baseline; explicit optional goals and actual elapsed/sample/execution
semantics precede any new training. Compare bounded learned dynamics and
joint action optimization before choosing a larger model. Quick Learning is
optional and separately qualified; Continuous Learning remains automatic.
Each ML slice explains the concept, data, quality/resource metrics, decisions
and failures to the operator. No physical experiments from documentation.

## Ordered implementation gates

Status 2026-12-11: C0/C1 CLOSED_SCOPED (coordinator accepted); C2 CLOSED_SCOPED offline execution (coordinator review/publication pending). [C2 checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md) records neutral compiler, explicit migration rejection and 8192-case host evidence; exact board admission and active runtime unchanged. [C1 checkpoint](checkpoints/2026-12-11-bloomml-c1-subset-qualification.md) records offline scope and unresolved quality/admission. C1 does not qualify ML for partial goals or permit physical control without existing required-sensor Safety.

C0 (this contract): freeze product target and identify differences against code;
preserve all previously tested work. No UX expansion.
C1: offline, hardware-free subset qualification of existing climate types, encoder,
policy and diagnostics, including minimal T and T/RH configurations, single output
each, coupled conflicts, missing/disabled/stale inputs and capabilities, multiple
actuator roles, no outputs, full set. Reuse existing tests, add only missing cases.
Report separate pass/fail for encoder, feasibility diagnostics and decision quality.
C2: neutral role/capability compiler and deterministic migration from existing
profile graph, with host fixtures; exact Mint and current board admission unchanged.
C3: adaptive dynamics prototype, model quality and existing evidence inventory; validate real data provenance, time alignment,
execution evidence, known coverage and independent holdout. Compare joint objective
against Rule, including tracking, energy or labeled proxy, switching and fault
behavior; define acceptance thresholds before evaluating untouched data.
Use actual/calibrated trajectories for a new hypothesis, not another broad synthetic
sweep. Model quality, inference parity, resource budget and runtime admission are
independent results. Negative evidence stays negative.
C4: qualify each supported hardware configuration and profile activation using the
existing H1/H2/H3 gates. H1 partial, native NVS operator-owned local follow-up,
H2/H3 not admitted at present; no claim that software qualification closes them.
Evolve the existing implementation (80/20), not a parallel architecture. Inputs,
Targets and Output remain independent; missing equipment never erases saved goals.
Assess the existing RH safety dependency for T-only by actual function-specific
risk and evidence; retain all current interlocks until separately qualified.
Use existing telemetry to correlate consumed measurements, configuration, cycle,
blocking reason and attempted/observed execution, without blocking the control loop.
No physical commands, gate relaxation or firmware change in C0-C3.
C5: qualify ML primary with deterministic fallback and independent Safety in a
separate approved progression; no activation until both model quality and hardware
prerequisites are demonstrated. H4 real-data work and supervised acceptance as
applicable. Correlate model identity, predictions, later observed effects and
validated learning progress using existing telemetry and replay. If failed, record
failure; maintain safe current runtime.
C6: align UI to proven runtime capabilities and real targets/decisions; reuse
existing recorded data for history, charts and simple diagnostic export. End-to-end
regression and standard publication gate.

## Drift prevention

Treat this target contract as a required review reference for changes in climate,
IPO profile compilation, training/feature contract and UI. Update acceptance
tests and this document together when a real capability is added. A changed
operator target or safety-relevant change must be explicitly documented; historical
Shadow-only evidence is not silently rewritten. No claims of all combinations
without coverage. Keep the existing safety and tool restrictions, single main
development branch, normal pre-push gate and Local Agent + GitHub Connector workflow.
