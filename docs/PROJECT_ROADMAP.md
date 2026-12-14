# BloomML — single product roadmap

Owner-confirmed 2026-12-14 (including lighting clarification). Design the full target once; implement in verified increments, not successive replacement MVPs. [Product direction](PRODUCT_DIRECTION.md) defines scope; [ML contract](ML_FIRST_CONTRACT.md) defines controller/learning requirements; [Current status](CURRENT_STATUS.md) reports evidence and blockers.

| Order | Scope / completion |
| --- | --- |
| 1 — CORE | Ordinary local Input/Targets/Output, ESP-owned persistent configuration, both Shelly and RF433, existing SD, one shared UI. Resolve outstanding access/runtime blockers through supported channels. Processing is observation only; no manual process links. |
| 2 — C4 temperature | One sensor, available heater/fan, actual goals, measured effects and SD correlation using existing Rule/ML Shadow, Safety and OutputSupervisor. Begin with the qualified subset; a functional slice is not the final MVP. |
| 3 — C4 joint climate | Add humidity (RH or VPD), coupled device effects, full CO2 measurement and active regulation and optional scheduled lighting, accounting for lamp heat and coupled effects in ML. Reuse user-defined day/night scheduler, independent overheat shutdown and existing OutputSupervisor; no autonomous intensity/photoperiod optimization. Implement incrementally with relevant equipment and protections. |
| 4 — C3/C5 ML-first | Qualify the joint policy across supported subsets; automatic Continuous Learning, persistent installation knowledge, confidence/readaptation, deterministic Rule comparison/fallback and independent Safety. Use only necessary research to answer concrete questions from the preceding slices. Current C3d candidates failed DEV; no automatic rerun. |
| 5 — C6 product acceptance | Real configured operation, shared Dashboard/Input/Output/Processing/Network, existing SD Datalogger, honest decision/learning diagnostics, recovery and measured native resources. Complete target includes CO2 regulation and optional scheduler-led lighting with ML climate coupling; no unsupported capability claims. |
| Later | Optional Quick Learning after working basic ML. Other capabilities (irrigation, additional transports, unrelated research or advanced UI) require a justified owner scope. |

C3 evidence: [C3d closeout](simulator/C3D_OFFLINE_QUALIFICATION.md), 216/216 DEV episodes, 33/33 focused tests, host scalar FP32 parity; none of three candidates qualified. Reuse real/calibrated trajectories, independent holdout and existing tools. No independent MPC roadmap, speculative simulator expansion, FINAL claim or large run merely to finish a historical plan. Rule remains authoritative until qualified ML transition.

M01–M06, TL08, stabilization and C0–C2 closed in recorded scopes; Q1/P1 accepted with limitations. [Prior roadmap and exact evidence](https://github.com/MichalMatu/bloomml/blob/39aaa9873258a50a85f92f652d57788e33b7a63e/docs/PROJECT_ROADMAP.md) retained, not repeated. Preserve real Safety, applicable hardware scope and tool restrictions. No new loaded experiments or automatic ML authority from this plan. Keep existing focused regressions and mandatory exact-source publication gate.

One controller, one configuration owner, one OutputSupervisor, one UI and logger. No parallel product plan.
