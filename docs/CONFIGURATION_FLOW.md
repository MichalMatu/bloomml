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

Input, Targets and Output edit one controller configuration. Forms hold temporary edits until the operator selects Save. One Save validates and applies the changes through the existing firmware transaction, commits them to NVS and confirms success after readback. The ordinary panel replaces its separate Apply, Save and Apply stored controls with that action. Reload and a second client read the committed ESP state. Restart restores valid saved configuration and applies safe-start rules. Invalid or interrupted changes retain the last valid configuration or surface an explicit fault.

## Existing owners to reuse

| Owner | Responsibility |
| --- | --- |
| `schemas/device-profile.v2.schema.json`, `web/src/domain/ipo-*.ts` | Typed configuration and input validation |
| `lib/ipo_profile/`, `IpoProfileJsonDecode.cpp`, neutral compiler/projection | Decode supported equipment, roles, sensor selection/priorities and goals; reject unsupported or ambiguous input |
| `IpoProfileActivationTransaction.h` | Single validated configuration transaction, safe transition, readback and rollback |
| `IpoProfileWire.h`, `IpoProfileNvsJournal.cpp` | Current configuration format and two-slot recovery journal |
| `RuntimeScheduleProfileOwner` | Day/night targets and active schedule |
| `RuntimeNeutralActivationGate` | Retain only genuine safe startup, identity, runtime validity and fault responsibilities; remove obsolete access/lab restrictions |
| `OutputSupervisor`, independent Safety | Sole physical execution owner, real physical constraints, stale/failed/uncertain transport handling |
| Existing status and SD telemetry | Report actual consumed measurements, goals, decisions, command and observation truth |

An empty or partial configuration is valid; missing equipment restricts feasible goals rather than creating a fake device. Inside/Outside measurement selection, day/night temperature, RH or VPD, CO2 and optional lighting schedule plus semantic equipment roles follow [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Each goal is optional per installation; the complete target includes active CO2 regulation and optional scheduler-led lighting with ML accounting for lamp heat. Reuse the current scheduled-light context and independent thermal shutdown; no mandatory action-schema extension. No manual process wiring or optimization weights. Shelly and RF433 are both normal supported transport targets. RF transmission is transport evidence only; actual physical state must not be fabricated.

Remove Mint from the panel, firmware boot configuration and profile selection. Read only the current configuration format. Remove legacy decoders, migrations and fallbacks to older profiles. When there is no valid current configuration, start with an empty inventory and report the reason in the panel. Keep two-slot recovery for the current format and run the existing safe-start checks before enabling equipment from a valid saved configuration.

See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md), [IO_MAP.md](IO_MAP.md), [ARCHITECTURE.md](ARCHITECTURE.md). Historical compatibility and qualification evidence: [previous configuration document](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/CONFIGURATION_FLOW.md).
