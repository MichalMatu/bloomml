# H1 partial hardware checkpoint — 2026-12-03

Firmware on ESP32-S3 CrowPanel: d10d5491eb4d0df9627fa37a219fbaa66228eb0c, physical transport disabled, thermal injection disabled, authorized USB port 130. Normal flash verified; 180-second boot capture PASS (18 records, no reset, 4664 B minimum observed main stack, 8.18 MB free PSRAM). M01–M06 remain CLOSED_SCOPED.

Evidence in agent-control results:
- la-bloomml-h1-fake-locked-boot-20261203-v1: DONE, strict PASS.
- la-bloomml-h1-fake-locked-soak-20261203-v1: 900 s, 87 records, no reset/disconnect/write error/queue drop. General soak PASS; freshness limit not enabled. SCD41 once 30730 ms old; no-data recovery logged, fresh measurements resumed at next recorded tick. Root cause of sensor stall unknown. SD absent initially; automatic flash fallback to SD after operator inserted card, 62 mounted records and 71 additional writes.
- la-bloomml-h1-mounted-sd-freshness-20261203-v1: 600 s, 56 records, all SD mounted, 66 new writes, zero new mount errors, zero write errors/drops, SCD41 maximum recorded age 0 ms, TP357 3604 ms, Xiaomi 3794 ms. Formal SD gate FAIL (eight historical mount errors before insertion); no reset, no disconnect, sensor age checks passed in observed samples.
- la-bloomml-h1-soak-diagnostics-20261203-v1: code 7b7da11fe76de12401b6e113154e37ef66e4cbf2, 16/16 Python tests; replay of 56 existing records confirms interval counters and unchanged lifetime SD gate. Host diagnostic-only change, no firmware behavior change.

H1 remains PARTIAL. Next: physical stale/invalid input and thermal recovery qualification, then independent RF receiver evidence; assess repeated sensor stalls if observed. Remaining independent physical stale/invalid, thermal and RF receiver acknowledgement; native NVS fault/recovery SKIPPED (operator-owned follow-up; do not retry blocked operation). No opening IPO gate or automatic H2/H3. Outputs remain fake-locked; RF transport not exercised in this iteration. Operator authorized safe socket control, but no real-output command issued. Preserve exact deployed SHA distinct from diagnostic tool revision.

## Clean SD boot and valid-input gate

- la-bloomml-h1-sd-clean-boot-20261203-v1: controlled ordinary reset (no reflash); 300 s, 30 records, 34 SD writes, no mount/write errors, no unexpected reset or disconnect. Strict SD and age checks PASS. First startup record before mount is allowed by the gate.
- la-bloomml-h1-input-safety-audit-20261203-v1: each sensor valid in 29/30 records, missing only at initial 1152 ms; all after 30 s valid/fresh. RTC trusted in 30/30 records. 16 successful display refresh logs, physical transport inactive. Missing-temperature safety reason observed at startup; no evidence of real relay actuation.
- la-bloomml-h1-valid-input-gate-20261203-v1: host-only diagnostic commit 9eb9427539b05def85dd7f365c59eb56b8e08e1f; 18/18 targeted tests. Replay PASS with 27 post-startup records; optional gate rejects absent sample despite zero reported age. Firmware still d10d549. H1 PARTIAL.

## Extended stability (bounded PASS)

Published task la-bloomml-h1-extended-stability-20261203-v1 DONE, exit 0: 1800 s, 175 valid records, 203 SD writes, zero errors/resets/disconnects, no physical transport. Raw capture directory unavailable after cleanup; published result remains evidence. See [night handoff](2026-12-03-bloomml-night-handoff.md). H1 PARTIAL.
