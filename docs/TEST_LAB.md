# BloomML Test Lab — integration plan and scope

Baseline: c94141c. Test-only first slice; no physical admission.

## TL01 inventory
- Virtual HIL (host): scripted input, virtual timestamps, shadow provider, role sink.
- Deterministic fake runtime: existing timestamp-driven scenario generator.
- Fault soak: stale/invalid/unavailable input, actuator rejects, latch/recovery.
- Runtime parity: Python replay fixtures and real C++ runtime.
- M06 vertical: real JSON decoder, graph selection, schedule, Rule, configured supervisor, fake transport, execution telemetry.
- LampSafety and IPO transaction/journal: component tests, not independent hardware qualification.
- Research v4/v5 simulator and MPC are separate from production climate-v6.

## TL02/TL03 initial slice
Reuse the M06 vertical fixture; record every attempted endpoint/state and compare Rule vs ML Shadow with valid, failed and nonfinite inference and recovery. No second Process or physical transport. make test-lab groups existing host gates in one reusable HOST_BUILD_DIR; cJSON from an existing ESP-IDF checkout is mandatory. Individual impacted tests remain the fast path. No downloads or firmware build.

## Next slices
TL02: extract scenario frames and virtual time from existing fixtures, with validity/age, schedule, device identities, deterministic seeds. TL03: structured per-tick trace of inputs, Rule, ML proposal/status, requested/resolved/attempted/observed outputs, virtual time; no fabricated physical ACK. TL04: matrix of novel cross-layer failure transitions, expected invariants, replay IDs. TL05: host-only H2 lifecycle lock/quiesce and H3 transaction denial/rollback; physical admission remains blocked by H1. TL06: timestamped SD/Shelly replay with provenance and aggregate power only. TL07: same fixtures on an explicitly isolated ESP32-S3 target; compare actual model/encoder versions, numerical tolerance, inference latency, heap/stack, watchdog and Rule invariance. Separate model/mock evidence. HIL is not Virtual HIL: hardware and real inference need exact firmware/model SHA and fresh independent isolation.

Existing ClimateInferenceProvider is the inference boundary. Do not enable MlActive or wire v4/v5 research model into climate-v6. First inventory exact deployed provider and compatible model artifacts. Keep ClosedIpoActivationGate closed, Mint boot and independent LampSafety unchanged. OutputSupervisor owns outputs. No flash, serial, RF, relay writes or production changes in initial Lab.

## TL02/TL03 scenario and trace slice
Host-only adapters live in test/lab/. ScenarioFrame separates raw inputs, virtual time and fake transport faults. Trace v1 emits one NDJSON record per tick, with raw vs selected input, Rule and shadow proposal, execution known mask, requested/resolved/attempted/observed endpoint truth. C++ compares full attempted commands including time, source, reason and transport result; trace validator compares per-cycle Rule/Shadow observable parity. Replay schema and general matrix are subsequent slices; this is four Mint scenarios, not real inference or hardware.

## TL04 thermal matrix slice
Nine additional virtual thermal frames use the real LampSafety and configured supervisor in Rule and fake ML Shadow. Exact trip and recovery boundaries, stale interruption, old deadline rejection and retrip; no physical claims. The trace is an observer reconstruction: on failed cycles the sink may substitute a fail-safe envelope internally, so context intents are not proof of the final safety envelope. Further trace refinement and independent hardware admission remain open.

## TL05 host lifecycle/activation slice
Exercise the real lifecycle executor, AutomationOff, runtime fault containment and resolver alongside the existing transaction with fake journal and test-only gate. Disabled can retain the scheduled lamp; deny until completed simulated OFF commands and explicit synthetic isolation. Rollback failure must quarantine, block normal commands after end(), and preserve independent safety priority. No claim of physical quiescence, real authentication, native NVS or production gate readiness. H1/H2/H3 physical gates remain unchanged.

## TL06 offline replay preparation
The existing calibration importer intentionally drops stale samples; the Lab adapter instead preserves missing/stale input frames and original sample intervals. Reuse the existing output-v2 decoder. `python -m tools.test_lab_replay --sd copied.JL [--meter copied.ndjson]` exports versioned input evidence with SHA256. Meter input explicitly uses unix_ms and apower; it remains a separate aggregate stream, not endpoint ACK. No implicit clock alignment, gap interpolation, invented targets, full runtime replay or real model qualification. A copied real capture, profile identity and verified synchronization are still needed before the C++ scenario bridge and hardware comparison.

## TL07 Stage13 host inference
Use the existing Stage13 Compat weights, not the legacy 128/15 EnvironmentModel. The current 44/6 contract matches its metadata; six added effective-action inputs were migrated with zero weights, not retrained. Generate an untracked C++ fixture from SHA-verified NPZ and validated canonical trace inputs. Compare real portable NumPy vs C++ inference on the 12 canonical vectors and verify real Process Rule/Shadow authority on four virtual ticks. No firmware or real HIL claim; integration with the full configured IPO trace and ESP32 timing/memory remain subsequent gates.

## TL07 configured IPO Stage13 slice
Optional `make test-lab-stage13` generates verified model weights, enables the existing IPO host fixture and compares real Stage13 Shadow against the same Rule scenarios. Four fault and nine thermal frames; every fake transport attempt must be identical to Rule. Model diagnostics remain separate from fake inference-failure fixtures. The default `make test-lab` disables the optional model binding. No production wiring or hardware proof.

## TL07 isolated ESP32-S3 benchmark
Separate ESP-IDF project under test/lab/esp32; no production component, output supervisor, RF, GPIO, BLE, sensor or NVS application binding. Reuse the same Stage13 provider and generated verified fixture. Run 1200 inference calls, 12 canonical vectors repeated, compare against NumPy tolerance 2e-5, report latency percentiles in microseconds, internal heap/PSRAM and stack high-water mark. These are isolated application metrics, not loaded production runtime performance. Generate weights with the existing Python fixture generator; export BLOOMML_LAB_STAGE13_DIR as the absolute generated-header directory (available during ESP-IDF component discovery). Configure IDF_TARGET=esp32s3 and build with a separate build directory and sdkconfig. PSRAM readings are meaningful only when PSRAM is enabled; this isolated build does not qualify production memory usage. Build only under current authorization. Never flash or open serial until the operator explicitly approves the target and independent output isolation is freshly confirmed. Hardware results remain NOT RUN.

## TL07 real-input CrowPanel Shadow candidate
The operator confirms the connected ESP32-S3 is the designated test board with SCD41, RTC, RF433 and safe test sockets. Use the existing real-input CrowPanel firmware composition, not the standalone benchmark image. Share the portable Stage13 provider with host and isolated lab; only an explicit generated-header environment opt-in binds it in real-input firmware. Default Rule config unchanged; Shadow remains non-authoritative. The runtime control owner owns inference and constant-space timing metrics; existing telemetry reporter emits model SHA, calls/failures and latency without changing SD schema. First build retains real outputs and thermal test disabled; existing sensors, clock, SD and display remain enabled as configured. No device write in build task. Before flashing verify correct port, a recoverable baseline image, exact candidate hash and configuration. Native NVS fault/recovery and IPO activation remain out of scope.

## TL07 hardware observation correction
First CrowPanel Shadow flash (5710262) verified and strict 300 s sensor/SD soak passed, but only one inference (1029 us). With unavailable physical transport, the control loop latched an actuator failure and subsequently skipped Process entirely; default decision mode in these cycles was Rule, not a controller mode switch. Do not clear the fault or fake transport completion. Explicit Lab-only fault observation, enabled only when real transport is unavailable, keeps fail-safe first, preserves its status and latch, samples existing inputs and evaluates the existing Process without sending normal commands. Execution remains unknown; estimated execution is reconciled with an empty known mask. Host fixture checks identical output attempts with observation off/on. Production default unchanged. The pre-flash logs also recorded SCD41 age 4066590 ms despite sample/available flags; this is a separate unresolved sensor recovery issue. One-shot recovery is never rearmed after a successful measurement, a code finding requiring its own regression; the cause of the original stall is not established.
