# BloomML — product direction

Current owner decision, 2026-12-14. See [owner scope](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/handoffs/BLOOMML_2026-12-13_PRODUCTION_UNLOCK.md) and [CURRENT_STATUS.md](CURRENT_STATUS.md) for what is actually implemented. This is the target, not a claim that the current installed image already meets it.

## Product

BloomML is a standalone local ESP32 climate controller. Local HTTP; AP/STA/AP+STA; Wi-Fi password/network access as the intended trust boundary. No cloud dependency, public Internet exposure, application login, owner proof, operator session or USB/desktop tool requirement in normal use. All clients on the trusted LAN can operate the panel; Wi-Fi is not isolation from other LAN clients.

Input + enabled Targets + available Output capabilities feed one adaptive joint climate controller, with Rule fallback, independent Safety, one OutputSupervisor, real observations and local learning. See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Rule is authoritative today; ML remains Shadow pending qualification.

## Operator experience

- Dashboard / Targets: current measurements and enabled day/night goals, actual decisions and output state. The first ML MVP includes temperature, humidity (RH or VPD), CO2 measurement and active regulation, and optional scheduled lighting whose heat and coupled effects inform ML. Goals and equipment remain optional per installation.
- Input: Add/Edit/Delete configured sensors, Inside/Outside roles and real measurements.
- Output: Add/Edit/Delete Shelly and RF433, semantic roles, OFF/AUTO/ON, actual state and available meters. RF transmit is not proof of relay state.
- Processing: observer only — ML decisions, Rule comparison/fallback, actual state and learning progress. Configure sensors in Input, functions in Output and goals in Targets; no manual process-to-device links.
- Datalogger: existing SD history, targets, decisions and command/observation evidence.
- Network: AP/STA/AP+STA, SSID/password and necessary network/time settings.
- ESP owns configuration; save through the existing validated transaction; reload, another client and restart reflect committed state. Temporary form editing only; no separate persistent browser profile as product truth.

Automatic Continuous Learning is required. Optional Quick Learning follows working basic ML and is not required for the first MVP. One shared React UI/design system. No redesign, duplicated registry or alternate control path. Device failures and unsupported goals are reported truthfully; absent optional equipment is not a blanket veto. Keep actual thermal protection, sensor freshness where relevant, dwell, fault/uncertainty handling, validated persistence and single execution ownership.

## Separate development surfaces

Serial, local developer preview, research v4/v5, physics/ML/MPC, simulation and Test Lab are developer tools, not prerequisites for product operation. Preserve research/production schema separation: v4 128/15, v5 228/25, current production climate-v6 44/6 (scheduled light level is already an ML context feature). Research runs only for concrete ML/product needs; no separate MPC work order. Do not silently import research profiles into the production contract. See [CONFIGURATION_FLOW.md](CONFIGURATION_FLOW.md), [ARCHITECTURE.md](ARCHITECTURE.md) and [PROJECT_LAYOUT.md](PROJECT_LAYOUT.md).

## Current order

[PROJECT_ROADMAP.md](PROJECT_ROADMAP.md): remove redundant product access and artificial execution restrictions, make normal configuration and both socket transports work, then resume C4 in increments and qualify ML across the complete target. Optional lamp ON/OFF follows the user-defined day/night scheduler; ML accounts for lamp heat and other coupled effects, while independent thermal Safety can switch it OFF on overheating. No autonomous photoperiod/intensity optimization or mandatory extra hardware. Design the complete system once; incremental implementation must not redefine the destination or introduce disposable MVP architectures. Do not turn laboratory evidence into product constraints. No loaded experiments or ML authority change without applicable qualification. Historical product decisions and receipts remain in [Git history](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/PRODUCT_DIRECTION.md).
