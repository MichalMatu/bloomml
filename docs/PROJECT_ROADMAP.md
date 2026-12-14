# BloomML — single product roadmap

Owner-confirmed 2026-12-14. **One integrated implementation of the complete target**, no partial product variants or routine intermediate acceptance stops. [Product direction](PRODUCT_DIRECTION.md), [ML contract](ML_FIRST_CONTRACT.md), [actual status and blockers](CURRENT_STATUS.md).

| Work within the same implementation | Required result |
| --- | --- |
| Configuration / execution | ESP-owned durable Input/Targets/Output, both Shelly and RF433, ordinary OFF/AUTO/ON, shared UI and truthful observations. Respect existing Safety and resolve known blockers through supported channels. |
| Coupled controller / learning | Define all supported device interactions, goal/capability semantics, delays and uncertainty together; one joint ML decision and automatic learning, temperature + humidity + CO2, optional scheduled lamp heat, Rule fallback, reliable persistence and recovery. No manual weights. |
| Transparency | Processing observer; full retained SD history and export, measurements/targets, ML rationale, Rule, Safety, command/observation and learning/performance. |
| Integrated acceptance | Exercise partial and full supported inventories, conflicting goals, restart/fault behavior, real qualified execution and model/resource quality. Existing focused tests and mandatory full exact-source publication gate. One final product acceptance; intermediate test results are evidence, not separate products. |

These are work packages, not ordered release gates; coordinate dependencies without restarting completed work. No additional authorization for loaded experiments or unqualified ML authority. Current Rule remains authoritative until qualified. Existing CORE/C3/C4/C5/C6 labels refer to prior evidence and work, not mandatory sequential products. C3d no candidate met DEV acceptance ([result](simulator/C3D_OFFLINE_QUALIFICATION.md)); targeted research only for concrete unresolved questions. No automatic sweep, FINAL claim or separate MPC plan. Quick Learning later. Irrigation and extra transports require justified owner scope.

Retain [previous roadmap and exact evidence](https://github.com/MichalMatu/bloomml/blob/05c34a70de20059252f6f67c009ee6a8582d90a5/docs/PROJECT_ROADMAP.md), including scoped M01–M06, TL08, C0–C2, Q1/P1. No repeated passed campaigns, safety weakening or bypass of tool restrictions.
