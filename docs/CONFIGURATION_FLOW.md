# BloomML — configuration flow

The ESP owns the controller configuration. See [current status](CURRENT_STATUS.md) for device verification.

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

Input, Targets and Output edit one controller configuration. Add, confirmed edit, removal, role/priority changes and target submission each directly invoke the existing serialized firmware transaction and NVS save. No global Save, dirty inventory or second confirmation step. Only a verified readback becomes the displayed configuration. Form input may remain local until submitted; on an uncertain result, reread authoritative storage before another mutation. A successful verified save restores previously requested automation when safe; explicitly paused or faulted operation is not silently rearmed. The panel reads the committed record and generation from `GET /api/v1/configuration` on load. The response must contain the authoritative decimal uint32 generation header, matching the generation inside every nonempty verified record. Missing or invalid generation evidence is a read failure, not a new empty configuration. An empty record with a nonzero generation identifies an older format requiring explicit replacement. The current record stores physical locators, not custom labels; the panel derives names from driver and address. The current BLE registry admits one runtime source per supported type (TP357/Xiaomi); discovery does not grant durable MAC-specific binding. Restart restores valid saved configuration and applies safe-start rules. Invalid or interrupted changes retain the last valid configuration or surface an explicit fault.

## Owners

| Owner | Responsibility |
| --- | --- |
| `schemas/device-profile.v2.schema.json`, `web/src/domain/ipo-*.ts` | Typed configuration and input validation |
| `lib/ipo_profile/`, `IpoProfileJsonDecode.cpp`, neutral compiler/projection | Decode supported equipment, roles, sensor selection/priorities and goals; reject unsupported or ambiguous input |
| `IpoProfileActivationTransaction.h` | Single validated configuration transaction, safe transition, readback and rollback |
| `IpoProfileWire.h`, `IpoProfileNvsJournal.cpp` | Current configuration format and two-slot recovery journal |
| `RuntimeScheduleProfileOwner` | Day/night targets and active schedule |
| `RuntimeNeutralActivationGate` | Check startup readiness for each configured endpoint |
| `OutputSupervisor`, independent Safety | Sole physical execution owner, real physical constraints, stale/failed/uncertain transport handling |
| Existing status and SD telemetry | Report actual consumed measurements, goals, decisions, command and observation truth |

An empty or partial configuration is valid; missing equipment restricts feasible goals rather than creating a fake device. Inside/Outside measurement selection, day/night temperature, RH or VPD, CO2 and optional lighting schedule plus semantic equipment roles follow [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md). Each goal is optional per installation; the complete target includes active CO2 regulation and optional scheduler-led lighting with ML accounting for lamp heat. Reuse the current scheduled-light context and independent thermal shutdown; no mandatory action-schema extension. No manual process wiring or optimization weights. Shelly and RF433 are both normal supported transport targets. RF transmission is transport evidence only; actual physical state must not be fabricated. RF433 supports the existing presets and custom ON/OFF codes, protocol, bit length, pulse duration and repeat count. Custom parameters are stored in the same checksummed profile record, validated by the existing radio codec and installed only through the quiesced OutputSupervisor activation boundary. Existing records without custom RF devices are unchanged. RF433 no longer requires operator OFF confirmation. The existing supervisor lifecycle issues qualified startup/transition OFF and checks transmission outcome; physical relay state remains unknown. Receiver observation, aggregate Shelly power inference and an independent master cutoff are deferred. Shelly identification uses a bounded read-only device-info request to the selected private IP/channel, then existing identity validation, fresh readback and durable identity pins. Relay ON does not prevent enrollment or normal supervisor admission. The existing supervisor owns startup/transition commands and verifies the actual result. The address field accepts a private IPv4 address, optionally wrapped in http:// or https:// with an optional trailing slash and surrounding whitespace; the existing canonical locator and local HTTP transport are unchanged. IP alone does not grant actuation. Enrollment is one idempotent firmware operation that advances discovery and qualification through the existing read-only worker; the panel does not use meter rows as authority. The save request carries the complete candidate and stored generation, without a prior preview token or separate durable save. Required physical preparation can precede that commit; an uncertain result is not automatically replayed.

New installations start with an empty inventory. The native panel accepts only a confirmed empty journal or the current record format. Historical formats are rejected; there is no product migration or replacement adapter. Incompatible historical device data may be explicitly cleared when necessary. The firmware retains two-slot recovery for the current format and checks endpoint readiness when restoring a saved configuration.

See [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md), [IO_MAP.md](IO_MAP.md), [ARCHITECTURE.md](ARCHITECTURE.md). Historical compatibility and qualification evidence: [previous configuration document](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/CONFIGURATION_FLOW.md).
