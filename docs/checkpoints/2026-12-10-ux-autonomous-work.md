# BloomML — historical autonomous UX checkpoint, 2026-12-10 (not an active work order)

Operator approved autonomous coding, functional-flow review, tests and architecture
reaudit while away for about three hours. Continue via Chat Bridge wakes and
bound Mac Local Agent tasks, never Codex, Work or GitHub Actions. This is a
working checkpoint, not a claim that the work is finished.

## Scope and design contract
- Preserve the accepted Input and navbar as the visual reference. English-only
  operator UI; concise labels; compact peer cards; horizontal related values;
  shared Nova/Radix/app-chrome components; no local styling/extra themes.
- One title in fixed navbar, page action on right; no repeated heading. Add/edit
  in dismissible shared sheets with body insets. No extra confirmation for ordinary
  edits, and no placeholder live values. Use actual status, explicit stale/missing.
- Input owns physical identity, enabled state, semantic channel assignment and
  primary/fallback. Keep quick role/priority on cards; independent T/RH/CO2/time
  mapping and enabled in a single edit sheet, no separate sources table.
- Processing consumes semantic signals; shows current source/availability,
  targets, day/night and process/output relationships without duplicate source
  assignment. Keep actual Rule authority and ML Shadow, protected CO2 safety.
- Output owns one physical controllable device per card, capability-dependent
  data and safe draft role mappings. Existing read-only Shelly observations and
  restricted RF maintenance stay truthful; do not invent commands, physical
  acknowledgements, telemetry associations or new hardware authority.
- Safety displays independent real interlocks and fixed limits. Dashboard is
  compact summary of actual data, not duplicated configuration. Network and
  Profile reuse existing functions. Do not expose inactive controls as functional.
- One draft owner, versioned offline persistence across refresh (separate from
  NVS and active firmware; validate/bound storage and handle corrupt or stale
  data without silently overwriting). No reopening blocked N3 import work.
- SCD41 already captures T/RH/CO2 in hardware; independent SCD41 T/RH API is
  missing. Plan read-only per-device evidence from existing cached registry,
  only implement source/API if independently admitted and tested. Never fake
  onboard readings from semantic BLE T/RH. No flash, serial, network writes,
  actuator writes or installation while unattended. No bypass of blocked actions.
- H0 PASS / H1 PARTIAL / H2-H3 NOT ADMITTED / IPO CLOSED. No NVS mutation,
  physical apply, change of safety policy or ML authority. Native NVS/recovery
  remains operator-owned local follow-up.

## Work order (resume on each bridge wake)
01a Input domain: typed device-scoped channel edits, atomic assignment, retain
    bindings when disabled. Focused tests. Read actual WIP UI for next step.
01b Input edit sheet: shared controls, name/enabled/channel roles and priority;
    keep one draft state; represent mixed roles honestly; stale/disabled status;
    test supported/unsupported/no-source/backup/duplicate/delete and desktop/mobile.
02  Processing: compact process cards with relevant semantic data and target
    settings; single link owner; no raw sensor selectors or duplicate target forms.
03  Output: one physical device card; consolidate draft device/actuator add and
    editor, only truthful metering/command state. Preserve safety and existing
    boundaries. No new live command.
04  Safety, Dashboard, Network, Profile: consistent compact composition;
    show stored/draft/active distinction in Profile, not redundant badges.
05  Persist local draft (versioned validated envelope, no control effects);
    test restore/invalid/corrupt/storage unavailable and reset/import semantics
    without retrying existing blocked import action.
06  Reaudit actual code and UI flow: single owner, dependency direction, cycles,
    repeated logic, unused paths and file/function sizes (500/80 lines warning).
    Extract real cohesive modules from growing ipo-setup-page/input-cards if
    needed; do not split solely for counts. Review new and legacy routes.
07  Run full web typecheck/lint/Vitest, both builds, existing offline browser
    regression with fixtures in isolated test browser (desktop/mobile,
    light/dark), inspect screenshots/behavior; do not automate the production
    Chrome chat. Fix scoped findings and rerun. Use existing tools; no heavy
    unrelated firmware gate during preview-only iteration. If changing firmware
    source, affected host tests and exact CrowPanel build required; no deploy.
08  Record actual PASS/FAIL/SKIP, exact diff/file sizes, issues and remaining
    API/hardware gaps in checkpoint + handoff. Preserve all WIP and source
    provenance; no premature publication: prior preview-only agreement remains
    until visual review/normal pre-push gate. User returns in ~3h; report actual
    completion, not estimated percentages. Stop autonomous loop when work is
    complete or blocked; continue other safe independent slices when possible.

Initial baseline: main 9be97900a6ff6b79b2fd9f74548faf7b93cda004; existing local
unpublished UI from la-bloomml-ux-global-navbar-20261210-v1, 28/28 focused PASS.
