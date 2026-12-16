# Agent notes — Growbox ML

## Repository identity

- repository: `MichalMatu/bloomml`
- repository id: `bloomml`
- agent binding: `815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5`
- source branch: `main`
- control branch: `agent-control`
- publishing branch: `gh-pages`

**Single-owner, unreleased development project (2026-12-15):** BloomML has no released versions or customer installations to maintain. Source, tests, documentation and offline research use `main` only. Do not create working, release, migration or compatibility branches unless the owner explicitly requests one. Temporary development failures are acceptable; diagnose the current code, fix it, qualify it and flash again. Do not build release-maintenance infrastructure for hypothetical future users. `agent-control` remains the Local Agent control plane, and `gh-pages` is publishing-only. Historical research branch names are provenance, not active instructions. The merge of experimental code onto `main` does not grant ML/MPC any authority over hardware; `tools/ml/`, `notebooks/` and research-only tests are separate from production.

Do not infer or substitute another repository. A different repository requires an explicit Chat Bridge rebind.

## Start here

Read [product direction](docs/PRODUCT_DIRECTION.md), [ML contract](docs/ML_FIRST_CONTRACT.md), [single roadmap](docs/PROJECT_ROADMAP.md) and [current status](docs/CURRENT_STATUS.md) before product work. [Documentation map](docs/README.md) locates technical references; read relevant subsystems only. Historical research and checkpoints never override the owner-confirmed target. Refresh GitHub main and daemon before writes. The [owner directive](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md) records the hardware scope. Historical evidence is not an active work order. Do not mix research v4/v5 with production climate-v6 or treat merged research as hardware authority.

## Current product format policy

Owner decision (2026-12-15): zero backward compatibility in the product. Admit only the current configuration, API and firmware contracts. Do not introduce migration or compatibility adapters. Incompatible historical device data may be cleared when necessary under the registered device scope; preserve working Wi-Fi and unrelated state where possible. Keep current-format integrity checks, atomic persistence and safe activation. Do not confuse transaction failure handling with firmware version maintenance. Keep historical fixtures and offline research isolated from product admission.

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

## Architecture and change discipline

FAST FLOW / 80-20 / SIMPLICITY FIRST / SUBTRACTION FIRST. Identify responsibility, owning layer, mutable-state owner, I/O, dependencies, side effects, resource costs and smallest relevant regression before a nontrivial edit. Implement the complete owner-defined system in one coherent scope; keep each change minimal and verifiable, not separate incomplete product variants or routine acceptance stops. Reuse existing owners; no parallel controller, registry, persistence, logger, UI framework, speculative factory or global state. Keep policy out of composition/coordinators/UI/transport/storage. No cyclic dependencies. Use narrow typed boundaries and bounded lifetimes. Review actual diff for duplication, testability and resource costs before completion. Preserve behavior with focused characterization for risky refactors; separate mechanical and behavior changes when practical. Size warnings (80-line function, 250-line class, 500-line source, >7 collaborators) are not automatic failures or reasons to refactor. Do not hand-refactor vendor/generated code. See [layout](docs/PROJECT_LAYOUT.md) and [architecture](docs/ARCHITECTURE.md).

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

## Hardware boundaries

Authorized growbox serial device: `/dev/cu.usbserial-110` (operator update 2026-12-12; same registered MAC a0:85:e3:f9:fc:14, replacing the former -130 port). No automatic substitution of another port.

Never open, probe, monitor, reset or flash `/dev/cu.usbserial-10`.
Do not use `/dev/cu.usbserial-1120` without explicit authorization.

Designated unloaded test sockets are authorized for bounded normal switching and live verification. Finish each bounded hardware test OFF; unrelated devices and loaded experiments are outside this authorization.

### Standing operator authorization — MVP FAST FLOW / SIMPLICITY FIRST (2026-12-14)

The [current owner directive](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md) confirms the designated BloomML test sockets are empty/unloaded and grants standing authorization for Add/Apply, normal manual ON/OFF/AUTO, qualified firmware installation and bounded live verification on these devices. Continue autonomously, including the registered \`/dev/cu.usbserial-110\` board. Do not ask again for permission or whether a load is connected at every task, flash, chat or poll. Carry this owner fact until changed or contradicted by concrete new evidence; elapsed time, new candidates or historical test-only isolation text do not invalidate it.

Firmware installation and physical output qualification are separate. The owner reconfirmed on 2026-12-16 that the designated test sockets are always safe for normal switching. Use the existing single `make flash` target; do not generate separate socket-preflight scripts or require repeat operator attestations. This standing fact applies only to the designated test bench and does not change independent physical Safety. On the standing owner-confirmed unloaded test bench, do not require a fresh operator OFF attestation solely because an identified unloaded test relay is ON or its state cannot be observed through the old status API or one-way RF. Zero watts alone does not establish unloaded status. Check the registered board, exclusive access, exact qualified image, applicable safe-start behavior and known bench scope. Resolve concrete endpoint identity/scope discrepancies or actual hazards before the affected hardware operation. Use normal OutputSupervisor control for any required output action; never bypass it or report unknown relay state as OFF. Independent physical observation remains required for physical qualification, not a blanket prerequisite to installing firmware on the known unloaded bench. Finish bounded switching tests OFF. No firmware rollback copies, older-image admission, automatic reflash of a prior version, or mandatory recovery image. If a flash or boot fails, stop hardware tests, diagnose and repair the current code, then qualify and flash it again. Keep device identity, image verification and independent Safety. No unapproved target, loaded experiment, raw transport bypass or change to ML authority. HTTP-only is the owner choice: no application administrator authentication; keep the panel on a trusted local network, without public exposure. Other LAN clients have access. Preserve real physical Safety. Keep ordinary configuration and output control available through the local panel. Use targeted changed-path regressions and mandatory publication gates; no repeated passed campaigns, redundant mock APIs or isolated locked-only milestones. A status poll means continue if safe. Continue independently while the verified conditions hold.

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

## Display and UI

Keep the native SSD1680 framebuffer/worker ownership, Clay C++20 with Clay-free C++17 public boundary and PSRAM scratch, donor excluded from builds; see [display contract](docs/DISPLAY_UI_PORT.md). No Arduino ownership transfer or Clay types in application boundary.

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
- Preserve research datasets, model artifacts, hardware captures and exact firmware evidence that cannot be reproduced from Git, and evidence needed to reproduce current development results. No mandatory firmware rollback artifacts. Do not clean active work or an owner's checkout.
- Use the existing focused verification paths and compatible incremental builds. Do not add a cache manager, archive manager or scheduled cleanup service.

## Verification selection

Use the smallest relevant gate first, then widen only as needed.

- docs/config-only: `git diff --check` plus relevant schema/config guard if touched;
- formatting/lint: `make check-fast` when `.venv` is available;
- portable/runtime C++: focused regression first, then `make test-host` for affected runtime/display boundaries;
- Python/ML tooling: focused pytest first, then the relevant broader Python suite;
- panel UI: `make test-layout`, and `make test-panel` when behavior/API changed;
- Clay/display: component/simulator tests and display host suite, then `make build` before production firmware integration claims; this selects the actual HTTP product with the native display;
- production firmware boundary/config changes: ESP-IDF build for the affected profile;
- hardware claims: exact-SHA Local Agent evidence on the authorized device.

Do not run expensive unrelated gates merely for ceremony, but do not skip the gate that covers the changed ownership/boundary.

## Completion rule

A commit proves publication, not execution. Exact-source full publication gate remains required; no skips, no repeated passed campaigns unrelated to the change. Hardware claims require exact-SHA physical evidence. Report exact commit, relevant checks, limitations and remaining verification. Update current status or resume in place; do not append duplicate policies or create a new historical report for routine work.

Historical detailed process and previous audits: [prior AGENTS.md](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/AGENTS.md) (reference, not additional active instructions).
