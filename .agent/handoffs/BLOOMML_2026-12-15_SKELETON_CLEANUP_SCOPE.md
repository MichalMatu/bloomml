# BloomML — skeleton cleanup scope (2026-12-15)

Owner request: consolidate actual application skeleton, remove obsolete variants and duplicate code, keep one archival branch and only development-relevant source on main. Archive baseline: archive/pre-skeleton-cleanup = e22c1e0e39a4ff38d150979bb8fea755204a88cb (remote verified). This archive does not contain unmerged local branch histories; prior blocked local maintenance is not retried.

S01 inventory done/0: .agent/results/bloomml-skeleton-s01-runtime-and-archive-audit-20261215-v1.json. Root CMake defaults legacy; quality gate clears environment and builds legacy, fake and CrowPanel real-input without explicitly enabling local HTTP. HTTP Wi-Fi provisioning starts independently; non-HTTP provisioning is console-flag gated. Coordinator polls concrete console every cycle; UART reads are zero-wait, console begin failure is not itself proof of a production boot failure. RF lab maintenance explicitly requires console. No physical terminal-free acceptance yet.

Existing agreed sequence S02 console independence, S03 canonical production variant, S04 subtraction, S05 configuration/tooling/test consolidation, S06 standalone verification. Proposed scope refinements from current owner question:
- P0: one boot/lifecycle composition and production HTTP build entry; ensure exact-product publication gate, preserve safety/ownership/rollback qualification. Remove legacy-specific checks only together with retired code and preserve shared behavior coverage.
- P0: normal runtime has no terminal/USB/host/Internet requirement. Diagnostics optional, narrow and bounded; no loss of needed local panel features, recovery paths, NVS profile restore or independent Safety. No USB-port activity until appropriate hardware stage.
- P0: audit actual configuration/activation ownership and persisted vs draft vs observed state; reuse existing transaction and owners, no new state store.
- P1: inspect duplicated functions, types/contracts, old API paths, profile flags and generated assets; retire only proven obsolete consumers and dependencies. Keep useful deterministic fixtures and ML research/test contracts; archive old product variants rather than deleting shared helpers blindly.
- P1: measure task/queue/stack/heap/PSRAM and hot-path costs; no speculative rewrites, no blanket resource reduction or weakening Safety.
- P1: boot and degraded-mode matrix (no USB, no Internet, unavailable Wi-Fi/sensor/SD, saved profile restore, optional peripherals; truthful states, safe output). Hardware acceptance separate and bounded.
- P1: simplify existing build commands and test gate; targeted regression per coherent edit, one exact-source final publication gate per candidate. Existing archive branch is history, not another active development branch.

Preserve current Rule authority, ML Shadow, independent Safety, OutputSupervisor, local HTTP UI and useful Research/Test Lab. No new engine, redesign, cloud dependency, or automatic firmware deployment in audit. Additions are proposals for owner review; no destructive historical local cleanup or code changes dispatched by this note.
