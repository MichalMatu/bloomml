# BloomML — product direction

Owner-confirmed 2026-12-14. This is the complete target, not a claim of deployed capability. [Current status](CURRENT_STATUS.md); [owner scope](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md).

BloomML is a standalone ESP32-S3 controller. The user configures only available Input (sensors), Output (equipment functions) and Targets (desired climate). One adaptive ML controller jointly controls feasible temperature, humidity (RH or VPD) and CO2 goals, learns real coupled effects and chooses compromises automatically. No manual process wiring or model weights. Optional lamp follows day/night scheduler; ML accounts for its heat, independent Safety can stop it on overheating. Goals and equipment are optional per installation, not separate products. See [ML contract](ML_FIRST_CONTRACT.md) for priorities and coupling.

## Operator experience

- Dashboard / Targets: measurements, enabled goals, day/night schedule and actual status.
- Input / Output: Add/Edit/Delete with direct verified persistence, sensor roles, equipment functions, normal OFF/AUTO/ON for Shelly and RF433, truthful observations and available meters. ESP owns persistent configuration; only open form fields are temporary. No separate global Save.
- Processing: observer only — ML decisions and rationale, Rule comparison/fallback, actual state and learning progress.
- Datalogger: full retained SD history, live view and export; measurements, targets, ML/Rule, Safety, commands, observed effects and learning/performance. Reuse existing SD logger.
- Network: local HTTP, AP/STA/AP+STA, Wi-Fi password/network access as trust boundary. No application login, owner proof, operator session or desktop/USB dependency in normal use. No public exposure; other LAN clients have access. Preserve independent physical Safety and reliable validation/recovery.

One shared UI, one decision owner, one OutputSupervisor, one logger. Automatic Continuous Learning required; Quick Learning later. Rule remains authoritative in the current implementation until ML is qualified. Missing equipment limits only affected goals; distinguish infeasibility and unknown physical state. No fake success. No cloud runtime dependency.

## Delivery

Design coupled capabilities together and implement the complete target as one coherent scope, not serial temperature-only or incomplete product flows. Tests are verification, not separate product milestones. Reuse existing code and qualified evidence, avoid duplicate architecture. Research/simulator/Kaggle only for a specific ML/product need; developer tools and v4/v5 research schemas are not product requirements. Preserve applicable physical Safety and authorized hardware scope. [Single roadmap](PROJECT_ROADMAP.md); [historical decisions](https://github.com/MichalMatu/bloomml/blob/05c34a70de20059252f6f67c009ee6a8582d90a5/docs/PRODUCT_DIRECTION.md).
