# Agent notes — Growbox ML

## Repository identity

- repository: `MichalMatu/bloomml`
- repository id: `bloomml`
- agent binding: `815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5`
- source branch: `main`
- control branch: `agent-control`
- publishing branch: `gh-pages`

**Single development branch (2026-11-07):** source, tests, documents and offline research now use `main`. Do not create a new working/research branch unless requested by the operator. `agent-control` remains the Local Agent control plane, and `gh-pages` is publishing-only. Historical research branch names are provenance, not active instructions. The merge of experimental code onto `main` does not grant ML/MPC any authority over hardware; `tools/ml/`, `notebooks/` and research-only tests are separate from production.

Do not infer or substitute another repository. A different repository requires an explicit Chat Bridge rebind.

## Product direction — current owner decision (2026-12-14)

[docs/PRODUCT_DIRECTION.md](docs/PRODUCT_DIRECTION.md) defines the product and [docs/ML_FIRST_CONTRACT.md](docs/ML_FIRST_CONTRACT.md) defines the controller. One local ESP32 HTTP climate controller, AP/STA/AP+STA; Wi-Fi/network access is the intended trust boundary, no public exposure. No application admin account, login, owner proof, cryptographic session or physical console requirement in normal use. ESP owns the committed configuration; the browser edits it. Normal Add/Edit/Delete/Save and actual OFF/AUTO/ON for Shelly and RF433 are mandatory. Remove obsolete access and lab-only product restrictions at source; do not create an alternate open mode. Preserve independent physical Safety, valid configuration, endpoint identity, stale-command/uncertain-write handling, truthful evidence and one OutputSupervisor. Rule authoritative, ML Shadow until qualified. One adaptive joint ML-primary target, Rule fallback, available measurements and enabled goals, partial inventory, local learning, existing SD Datalogger. No second controller, no repeated accepted campaigns. Tool restrictions remain applicable.

## Bootstrap

For a fresh task read, in order:

1. `AGENTS.md`
2. `docs/README.md`
3. `docs/ML_FIRST_CONTRACT.md` and `docs/CURRENT_STATUS.md`
4. `docs/CONFIGURATION_FLOW.md` (ESP-owned configuration, actual vs planned capabilities and validated runtime changes)
5. `docs/PRODUCT_DIRECTION.md` (operator product, schema boundaries)
6. `docs/ARCHITECTURE.md`
7. `docs/PROJECT_ROADMAP.md`
8. the specific subsystem document for the change: `docs/NATIVE_ADMIN.md` for commissioning, `docs/TEST_LAB.md` for verification, `docs/DISPLAY_UI_PORT.md` for display.

Then fetch fresh `main` and `agent-control:.agent/status/daemon.json` before any write or Local Agent task.

Historical Stage27/Stage28 handoffs, temporary prompts and superseded audits are not live documentation. Use `docs/HISTORY.md`, `docs/CHANGELOG.md` and Git history when historical evidence is needed.

**Current CORE SIMPLIFICATION + RUNTIME UNLOCK (2026-12-14):** [owner decision](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md), [current status](docs/CURRENT_STATUS.md), [resume](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_SUPERVISOR_RESUME.md). C4 paused. Prior Shelly restricted physical evidence is credited; open-panel Shelly and RF433 are not yet accepted. Remove artificial blockers and dead code, not actual Safety. The single executor integrates one coherent candidate and mandatory exact-source gate; do not compete on the main worktree.

Research documents such as `DATA_CONTRACT.md`, `CONFIG_MATRIX.*` and `docs/simulator/*` may describe the older v4 128-feature/15-output toolchain. Do not treat them as the production climate-v6 runtime contract unless the task explicitly targets that research toolchain.

## Work mode

Use direct GitHub for bounded source/config/documentation changes when the exact diff and manual exact-source gates can verify the result. Do not execute GitHub Actions in this work mode.

Use ChatGPT Sandbox for repository-only execution when matching source/dependency packs exist. Canonical details are in `docs/SANDBOX_EXECUTION_FLOW.md`.

Use Local Agent for Mac-local toolchains, local simulator assets not represented in the sandbox, USB/serial, flashing, physical-board observation and other machine-specific evidence.

Every executable Local Agent task for this repository must contain exactly:

```json
{
  "agent_binding": "815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5",
  "work_branch": "main",
  "resources": []
}
```

Task ids/payloads are immutable. Read terminal `.agent/results/<task-id>.json` before claiming success. Never launch or delegate to local Codex from a Local Agent task.

`agent-control` is control-plane state only; never use it for product code. Do not race direct writes against an active Local Agent task on the same source branch.

## Architecture-first implementation gate

For every non-trivial change, determine the architecture before writing implementation code.

Before editing, identify:

- the responsibility being added or changed;
- the owning layer/module from `docs/PROJECT_LAYOUT.md`;
- the single owner of mutable state;
- inputs/outputs and dependency direction;
- hardware, storage, network and UI side effects;
- ESP32-S3 RAM/CPU/flash/hot-path impact where applicable;
- the smallest focused tests that can prove the behavior.

Do not attach a new responsibility to an existing class merely because it already has convenient access to the required state. If the feature introduces an independently changing responsibility, create or extend a focused module and keep the existing coordinator/composition object thin.

For substantial work use this order:

`UNDERSTAND -> DESIGN BOUNDARIES -> IMPLEMENT MINIMAL VERTICAL SLICE -> TEST -> REVIEW ARCHITECTURE -> SIMPLIFY -> COMPLETE`

Do not intentionally land a shortcut with a plan to clean it up later unless the operator explicitly requests a temporary experiment.

## Dependency and ownership rules

Keep dependency direction explicit:

- `lib/environment_control/` is portable domain/control code and must not depend on ESP-IDF, hardware drivers, UI, filesystem or `src/` runtime code;
- `src/climate/runtime/core/RealInputRuntimeComposition.*` owns construction/lifetime wiring, not control policy;
- `src/climate/runtime/core/RealInputRuntimeCoordinator.*` owns cycle orchestration, not transport protocol, persistence implementation or UI rendering;
- `src/climate/output/` owns configured-output policy/execution; normal configured physical output ownership stays with `OutputSupervisor`;
- `src/climate/rf433/` is transport/protocol and must not acquire climate policy;
- `src/climate/display/` and Clay UI remain observers and must not become control/output owners;
- storage/persistence code stores durable state but does not decide climate policy;
- `tools/` and research ML code do not become production runtime authority by convenience.

Do not introduce circular dependencies to avoid extracting a small shared model. Prefer a narrow growbox-owned data boundary over leaking framework/library types across layers.

## Anti-God-object and cohesion rules

Every class/module must have one primary reason to change.

Do not create or grow:

- manager-of-everything or controller-of-everything objects;
- mutable global state containers;
- utility dumping grounds;
- UI handlers containing domain/control logic;
- transport classes containing policy;
- persistence classes containing orchestration;
- giant switch/if chains that mix unrelated subsystem responsibilities.

Treat these as architecture warnings, not automatic failures:

- production function >= 80 lines;
- class >= 250 lines;
- production source file >= 500 lines;
- constructor requiring more than 7 collaborators;
- one module exposing unrelated groups of methods.

Existing oversized files are not permission to keep growing them, but size alone is not a refactor priority. The 2026-09-20 follow-up audit corrected the original size-only watchlist:

- `lib/environment_control/src/SafetySupervisor.cpp` is legacy-only; preserve it unless legacy work requires a bounded change;
- `tools/panel/static/js/form.js` is host/panel tooling, not production firmware authority;
- `src/demo/protocol/ScenarioWireCodec.cpp` is legacy/demo protocol code, not the climate-v6 production path.

The first confirmed production cohesion issue was `lib/environment_control/src/climate/ClimateRuntimeController.cpp`: stateless Rule generation, arbitration and safety policy were extracted into `ClimatePolicy.*` on 2026-09-20. Keep that boundary: `ClimatePolicy` owns stateless policy evaluation; `ClimateRuntimeController` owns stateful trend/effective-action estimation, ML orchestration and execution reconciliation.

Generated files, pinned third-party/vendor code and large test fixtures are exempt from size heuristics. Do not hand-refactor generated or pinned vendor code to satisfy style metrics.

## Interfaces and abstractions

Create abstractions at real boundaries, not everywhere.

Interfaces should be narrow and consumer-oriented. Add one when there is an architectural boundary, a meaningful test seam or genuinely interchangeable implementations. Do not create speculative factories, generic manager hierarchies or one-implementation interfaces solely to appear "clean".

Prefer:

- composition over inheritance;
- explicit ownership/lifetimes;
- immutable or single-owner state where practical;
- typed domain objects over long primitive parameter lists;
- pure functions for transformations/decisions;
- focused helpers local to the subsystem that owns the rule.

Avoid hidden side effects, duplicated state, temporal coupling and new global mutable state.

## ESP32-S3 hot-path/resource rules

For firmware/runtime changes:

- keep blocking I/O, e-ink waits, filesystem/network waits and long diagnostics outside the 1-second control hot path;
- avoid per-cycle heap churn and unbounded allocation in production control paths;
- prefer static/bounded storage where lifetime and maximum size are known;
- do not move large persistent buffers into scarce internal DRAM without measurement;
- use PSRAM intentionally for suitable bulk/non-latency-critical storage, while keeping DMA/capability requirements explicit;
- bounded queues/tasks must have a clear owner, capacity and overflow/failure behavior;
- a resource optimization must preserve ownership and safety semantics, not trade correctness for lower RAM.

When adding a recurring task, queue, cache or buffer, state its expected size/cadence and verify the affected diagnostics/build profile.

## Change discipline

Prefer the smallest production-quality change that fits the intended architecture.

When touching problematic legacy code:

1. do not make the structural problem worse;
2. preserve behavior with characterization/focused tests before risky refactoring;
3. extract a boundary when it is needed for the current change;
4. avoid broad cleanup unrelated to the task;
5. keep behavior change and large mechanical refactor separate when practical.

A passing test is not enough if the change introduces duplicated ownership, wrong dependency direction or a new God object.

## Architecture completion gate

Before considering a non-trivial implementation complete, review the diff and answer:

- Does every changed module still have one clear responsibility?
- Did a coordinator/composition/controller gain policy it should delegate?
- Did any central file grow when a focused module would be clearer?
- Is mutable state owned in one obvious place?
- Are dependency directions still correct?
- Did UI/display/transport/storage gain control authority accidentally?
- Is there duplicated policy or duplicated persisted/runtime state?
- Can core behavior be tested without booting the whole firmware?
- Did the change add unnecessary abstractions or framework leakage?
- Are RAM/CPU/task/queue costs bounded for firmware changes?
- Is the directory placement obvious to a new developer?

If the change introduces an architectural problem, fix that problem before declaring the work complete.

## Hardware boundaries

Authorized growbox serial device: `/dev/cu.usbserial-110` (operator update 2026-12-12; same registered MAC a0:85:e3:f9:fc:14, replacing the former -130 port). No automatic substitution of another port.

Never open, probe, monitor, reset or flash `/dev/cu.usbserial-10`.
Do not use `/dev/cu.usbserial-1120` without explicit authorization.

Designated unloaded test sockets are authorized for bounded normal switching and live verification. Finish each bounded hardware test OFF; unrelated devices and loaded experiments are outside this authorization.

### Standing operator authorization — MVP FAST FLOW / SIMPLICITY FIRST (2026-12-14)

The [current owner directive](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md) confirms the designated BloomML test sockets are empty/unloaded and grants standing authorization for Add/Apply, normal manual ON/OFF/AUTO, qualified firmware installation and bounded live verification on these devices. Continue autonomously, including the registered \`/dev/cu.usbserial-110\` board. Do not ask again for permission or whether a load is connected at every task, flash, chat or poll. Carry this owner fact until changed or contradicted by concrete new evidence; elapsed time, new candidates or historical test-only isolation text do not invalidate it.

Verify actual registered target and exclusive access, candidate/rollback, endpoint identity, real Safety and truthful physical readback. No unapproved target, loaded experiment, raw transport bypass or change to ML authority. HTTP-only is the owner choice: no application administrator authentication; keep the panel on a trusted local network, without public exposure. Other LAN clients have access. Preserve real physical Safety. Delete artificial/global/lab-only blockers, their dead code and obsolete tests. Use targeted changed-path regressions and mandatory publication gates; no repeated passed campaigns, redundant mock APIs or isolated locked-only milestones. A status poll means continue if safe. Stop only for an actual new material blocker or changed conditions.

## Frozen ownership/safety rules

- current deployed Rule remains authoritative until qualification; target is ML primary and Rule comparison/fallback;
- current ML remains Shadow/research-only until separate admission; no unqualified override;
- `OutputSupervisor` is the only normal owner of configured physical outputs;
- unavailable transport must not fabricate successful execution;
- one-way RF completion is transport evidence, not physical acknowledgement;
- raw RF remains restricted to explicit maintenance handling;
- lamp thermal trip remains `>= 28 C`;
- lamp recovery remains `<= 26 C` continuously for 10 minutes;
- e-ink/UI code is observer-side and must not mutate control or safety state;
- slow display work must stay outside the control hot path.

## Current display-port boundary

`vendor/litegraph_epd_port/` is read-only donor/reference material and must stay excluded from builds.

The production-integrated Clay component lives under `lib/growbox_clay_ui/`. It is C++20 internally and exposes only growbox-owned C++17-compatible, Clay-free public types. It now renders the existing semantic `DisplayPageModel` directly into the single framebuffer owned by the native SSD1680 backend, behind the existing asynchronous display transaction. The display service owns one persistent Clay scratch arena in PSRAM; Clay does not own the framebuffer, worker, navigation, refresh confirmation or hardware.

Display UI Port Phases 4-6 are integrated. Phase 5 added growbox-owned native ESP-IDF buttons with stable-edge debounce while `DisplayRuntimeController` remained the navigation owner. Phase 6 merged as `b64a7f294da716b59d7ca2a819f938f52ba726b0` and adds only a read-only four-page chooser; temporary selection does not become control, output, persistence or safety authority. Exact-SHA Phase 7 autonomous qualification on `/dev/cu.usbserial-120` confirmed healthy full/reduced-partial display operation and resource margins with outputs fake-locked. Manual physical key/visual checks remain, and SCD41 was absent from that capture.

Do not replace the native SSD1680 backend, copy Arduino hardware ownership into production, or expose `Clay_*` types across the component boundary.

## Native web UI — strict design-system rule (2026-12-05)

Use the existing React / TypeScript / Vite, shadcn/ui Radix Nova,
Tailwind CSS and Lucide stack. The existing app-chrome and global theme
are the single layout and visual owners. All feature screens must compose
these shared components with their default control styling. No page-specific
CSS, inline styles, className overrides, custom control heights, duplicate
themes or hand-drawn equivalents of standard controls. If a layout is
genuinely missing, add one reusable shared component, not a local patch.
Use ESLint as an enforced gate, not a discretionary design guideline.
Do not add another CSS/UI framework. Preserve responsive and light/dark
behavior. Test the actual UI at mobile and desktop widths before claiming
visual acceptance. Do not fabricate live status or expose inactive controls
as working functionality.

## Panel UI layout rule (legacy host tool)

Inside pot/actuator/target cards, related fields stay horizontal. Do not turn compact multi-field cards into vertical stacks or full-width mini-cells.

Canonical patterns:

- sensors: `.pot-card-sensors`;
- targets/cultivation: `.compact-row` + `.mini-cell`;
- actuators: horizontal `.field-stack`;
- pot cards: common `--pot-card-w` sizing.

### Układ strony

- left column: `card-stack` with Control, Sensors, Targets and Actuators;
- right column: live sensor/output state and `panel-actions`;
- previous state and other panel-action views open in one movable panel modal: `#modal-backdrop` -> `.panel-modal.modal--wide`.

### Antywzorzec

- vertical field stacks inside compact pot/cultivation cards;
- full-width mini-cells when related fields belong side by side;
- uneven two-column grids with large empty gaps;
- separate modal/tab layouts for views already owned by the single panel modal.

After changing `tools/panel/static/js/form.js` or `tools/panel/static/panel.css` run:

```bash
.venv/bin/python -m pytest tests/test_panel_layout.py -q
```

## QA workspace and storage policy

- Reuse the registered managed checkout, compatible incremental build directories, host SDKs, package-manager stores and browser cache. Keep the existing TensorFlow research environment and distinct incompatible firmware profiles.
- Do not create per-test checkout clones or archive complete QA workspaces, including after failed tests. Never retain copies of `.git`, dependency trees or reproducible build caches as routine QA evidence.
- Retain the exact source SHA, selected checks, outcome, necessary diagnostics and unique unpublished work. Remove only disposable test outputs after descendants exit and durable evidence exists, regardless of outcome.
- Preserve research datasets, model artifacts, hardware captures and exact firmware evidence that cannot be reproduced from Git, and required release/rollback state. Do not clean active work or an owner's checkout.
- Use the existing focused verification paths and compatible incremental builds. Do not add a cache manager, archive manager or scheduled cleanup service.

## Verification selection

Use the smallest relevant gate first, then widen only as needed.

- docs/config-only: `git diff --check` plus relevant schema/config guard if touched;
- formatting/lint: `make check-fast` when `.venv` is available;
- portable/runtime C++: focused regression first, then `make test-host` for affected runtime/display boundaries;
- Python/ML tooling: focused pytest first, then the relevant broader Python suite;
- panel UI: `make test-layout`, and `make test-panel` when behavior/API changed;
- Clay/display: component/simulator tests and display host suite, then `make build-crowpanel` before production firmware integration claims; generic `make build` is not sufficient because its default app mode does not compile the CrowPanel real-input display path;
- production firmware boundary/config changes: ESP-IDF build for the affected profile;
- hardware claims: exact-SHA Local Agent evidence on the authorized device.

Do not run expensive unrelated gates merely for ceremony, but do not skip the gate that covers the changed ownership/boundary.

## Completion rule

A commit proves publication, not execution. Report the exact commit plus relevant completed checks. Hardware claims require exact-SHA physical evidence.
