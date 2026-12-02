# M06 — software integration closeout (2026-12-03)

Status: CLOSED_SCOPED — host/fake integration and offline configurator; NOT physical deployment.
Qualified source: f5a9a971a2b535c423b913c9c1f4ab985c9e01ed
Previous published recovery: 4173cb2d53f1114db9f6b43256b2663c5a3db6f9

Evidence in agent-control .agent/results:
- la-bloomml-m06-ipo-vertical-host-20261203-v2: DONE, focused JSON/Rule/supervisor test PASS.
- la-bloomml-m06-ipo-observer-fault-20261203-v1: DONE, observer, day/night schedule, dwell, failed transport and fault latch PASS.
- la-bloomml-m06-final-regression-20261203-v1: DONE, exact qualified source, host 63/63 CTest entries, Python 13/13, web 117/117 (gate and production build), three architecture guards PASS, CrowPanel build PASS (0xd3e00, 79% application partition free). Existing Vite 3D chunk size warning does not fail gate.

Coverage: real cJSON decoder and Mint fixture; typed/wire/browser admission and status distinctions; v1/v2 profile codec and fake NVS journal; input registry variants/fallback/stale/missing/invalid readings; all 128 output-role subsets, empty/duplicate/missing adapter rejection; existing Rule arbitration; day/night CO2 settings; one configured supervisor and read-only output telemetry separating request, transport result and independent physical observation. Variant matrix and persistence are covered by component regressions, not by an end-to-end run for every combination.

Architecture review: final integration diff changes only three test/build files; test-only snapshot provider supplies fake readings and clock hour via existing selector and schedule projection; uses existing Process, configured equipment, resolver, executor and telemetry. It does not instantiate the entire hardware composition or demonstrate native driver/clock equivalence. No parallel controller, new production state, hot-path allocation or firmware changes in integration slice. The previously recovered admission/UI changes were qualified separately and again here. Rule diagnostic/ventilation directional criteria were reviewed; conditional ventilation is a heuristic, not validated physical efficacy. No new resource timing or stack measurement.

Limits: no physical tests, flash, NVS writes, live activation or hardware acknowledgement. H0 historical PASS; H1 PARTIAL; H2/H3 NOT ADMITTED; native NVS SKIPPED (operator-owned follow-up); ClosedIpoActivationGate remains closed, Mint boot unchanged, ML/MPC shadow-only, OutputSupervisor sole normal owner. Hardware phase requires separate operator decision. No automatic transition.
