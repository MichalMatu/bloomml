# BloomML — configuration flow

Target under CORE SIMPLIFICATION (2026-12-14); see [CURRENT_STATUS.md](CURRENT_STATUS.md) for actual state. ESP is the configuration source of truth. No application access ceremony.

## Product flow

```text
Input / Targets / Output forms
  -> existing typed configuration decoder and validator
  -> one serialized configuration transaction
  -> committed ESP configuration + existing durable journal
  -> neutral inventory / input selection / schedule / capability projection
  -> existing climate controller -> Safety -> OutputSupervisor -> adapters
  -> actual status and existing SD history -> panel
```

Add/Edit/Delete/Save targets is a normal validated device configuration change. Temporary form editing is allowed; browser localStorage must not remain a second persistent product configuration. Reload and a second client read committed ESP state. Restart restores valid saved configuration and applies genuine safe-start rules. Invalid or interrupted changes retain the last valid configuration or an explicit real fault. No separate user-facing preview/activation/owner-proof ceremony.

## Existing owners to reuse

| Owner | Responsibility |
| --- | --- |
| `schemas/device-profile.v2.schema.json`, `web/src/domain/ipo-*.ts` | Typed device/profile compatibility and input validation; not an independent persistent browser owner |
| `lib/ipo_profile/`, `IpoProfileJsonDecode.cpp`, neutral compiler/projection | Decode supported equipment, roles, sensor selection/priorities and goals; reject unsupported or ambiguous input |
| `IpoProfileActivationTransaction.h` | Single validated configuration transaction, safe transition, readback and rollback |
| `IpoProfileWire.h`, `IpoProfileNvsJournal.cpp` | Existing versioned persistent records and two-slot journal; preserve recovery compatibility |
| `RuntimeScheduleProfileOwner` | Day/night targets and active schedule |
| `RuntimeNeutralActivationGate` | Retain only genuine safe startup, identity, runtime validity and fault responsibilities; remove obsolete access/lab restrictions |
| `OutputSupervisor`, independent Safety | Sole physical execution owner, real physical constraints, stale/failed/uncertain transport handling |
| Existing status and SD telemetry | Report actual consumed measurements, goals, decisions, command and observation truth |

An empty or partial configuration is valid; missing equipment restricts feasible goals rather than creating a fake device. Inside/Outside measurement selection, day/night temperature, RH or VPD, CO2 and optional lighting schedule plus semantic equipment roles follow [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Each goal is optional per installation; the complete target includes active CO2 regulation and optional scheduler-led lighting with ML accounting for lamp heat. Reuse the current scheduled-light context and independent thermal shutdown; no mandatory action-schema extension. No manual process wiring or optimization weights. Shelly and RF433 are both normal supported transport targets. RF transmission is transport evidence only; actual physical state must not be fabricated.

Preserve current profile schema and compatibility where practical. Do not silently migrate research v4/v5 profiles into production climate-v6. Existing fixed Mint values and lab bindings are historical reference, not product defaults or compulsory inventory. Real Safety and actual hardware limitations remain; no new configuration owner or engine.

See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md), [IO_MAP.md](IO_MAP.md), [ARCHITECTURE.md](ARCHITECTURE.md). Historical compatibility and qualification evidence: [previous configuration document](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/CONFIGURATION_FLOW.md).
