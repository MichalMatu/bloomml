# Repository readiness — 2026-12-05

Baseline 0321a06862c7910e92bb26a38c04af7697bdd865. Read-only inventory receipt
la-bloomml-repository-audit-20261205-v1: 1080 tracked files, 270 climate source
files / 29321 lines, 44 admin, 19 network, 14 console, 9 diagnostics, 9 profile,
8 core, 7 schedule, 4 telemetry runtime files. File sizes are warning signals,
not reasons to split cohesive modules. Exclude vendor/generated/legacy/research
from automatic production cleanup.

## Scoped changes and rationale

- Maintenance owner: separate raw dispatch/polling from lifecycle tick and
  deduplicate transport admission. Keep the same state owner, deadlines,
  failure lock, safety order and exact transport correlation. No new
  mutable state, task, queue, allocations, output authority or dependencies.
- Test Lab: five red regression cases exposed absent/invalid firmware identity
  false PASS; focused 14-case green and Ruff receipt
  la-bloomml-repository-prepare-20261205-v1. Exact SHA is necessary, not
  sufficient to prove same boot; record that uncertainty. Avoid second SD parse.
- Isolate Lab CMake options from ordinary host tests, reuse a single dedicated
  cache sequentially, add explicit native admin host + Python gate, and verify
  the exact CTest registrations. Missing dependencies fail closed.
- Consolidate the active handoff and status/port/roadmap/layout docs. Preserve
  historical evidence in Git and dated checkpoints.

## Further review, not automatic refactor

The 535-line maintenance file, 488-line console system commands, 440-line
display backend, 433-line status JSON header, 426-line IPO decoder and
396-line runtime bootstrap merit targeted cohesion review when touched.
The 644-line IPO web page is a separate frontend concern. Do not move
transport policy into admin, hardware into portable libraries, or display
logic into the control loop. Do not add a generic manager or duplicate
runtime state merely to reduce line counts.

## Qualification

The authoritative qualification is the terminal receipt
la-bloomml-repository-qualify-20261205-v2 (exact resulting commit and executed
checks). Host, synthetic crypto and compile evidence cannot qualify physical
TLS, switching, timing or resource headroom. No USB open, flash, device
reset, credential handling or real output access in repository preparation.
Native read-only hardware acceptance remains HOLD; H1 PARTIAL, H2/H3 NOT ADMITTED.

## Independent BLE diagnostic refinement

The scanner now captures both cached measurements and packet counters under
one mutex acquisition instead of eight separate acquisitions in telemetry.
No additional task, persistent cache or change to LampSafety authority.
Lock failure produces invalid samples and zero unavailable counters in the
existing format. No sensor freshness timestamp is advanced by a read.
Host gate 9/9, replay 14/14 and five architecture guards PASS in
la-bloomml-ble-diagnostics-coherent-snapshot-20261205-v1. Exact-source
native build and publication are tracked by the terminal receipt
la-bloomml-ble-diagnostics-native-qualification-20261205-v1.
SCD41 duplicate-poll regression reproduced separately; its incomplete
changes are not included here. RTC Rule/schedule already share one read
per cycle; preserve the independent lamp safety input. No device action.
