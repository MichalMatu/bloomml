# H1 partial hardware checkpoint — 2026-12-03

Firmware on ESP32-S3 CrowPanel: d10d5491eb4d0df9627fa37a219fbaa66228eb0c, physical transport disabled, thermal injection disabled, authorized USB port 130. Normal flash verified; 180-second boot capture PASS (18 records, no reset, 4664 B minimum observed main stack, 8.18 MB free PSRAM). M01–M06 remain CLOSED_SCOPED.

Evidence in agent-control results:
- la-bloomml-h1-fake-locked-boot-20261203-v1: DONE, strict PASS.
- la-bloomml-h1-fake-locked-soak-20261203-v1: 900 s, 87 records, no reset/disconnect/write error/queue drop. General soak PASS; freshness limit not enabled. SCD41 once 30730 ms old; no-data recovery logged, fresh measurements resumed at next recorded tick. Root cause of sensor stall unknown. SD absent initially; automatic flash fallback to SD after operator inserted card, 62 mounted records and 71 additional writes.
- la-bloomml-h1-mounted-sd-freshness-20261203-v1: 600 s, 56 records, all SD mounted, 66 new writes, zero new mount errors, zero write errors/drops, SCD41 maximum recorded age 0 ms, TP357 3604 ms, Xiaomi 3794 ms. Formal SD gate FAIL (eight historical mount errors before insertion); no reset, no disconnect, sensor age checks passed in observed samples.
- la-bloomml-h1-soak-diagnostics-20261203-v1: code 7b7da11fe76de12401b6e113154e37ef66e4cbf2, 16/16 Python tests; replay of 56 existing records confirms interval counters and unchanged lifetime SD gate. Host diagnostic-only change, no firmware behavior change.

H1 remains PARTIAL. Next: clean normal boot with SD already inserted, strict SD and freshness test; assess repeated sensor stalls if observed. Remaining independent physical stale/invalid, thermal, RF receiver acknowledgement and longer stability; native NVS fault/recovery SKIPPED (operator-owned follow-up; do not retry blocked operation). No opening IPO gate or automatic H2/H3. Outputs remain fake-locked; RF transport not exercised in this iteration. Operator authorized safe socket control, but no real-output command issued. Preserve exact deployed SHA distinct from diagnostic tool revision.
