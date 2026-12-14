# N8R8 memory audit — 2026-12-05

For the ML-first target use [ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md)
and [technical audit](AUDIT_STATUS.md). Measurements and unfinished optimization proposals below are historical
exact-build observations, not current instructions or a free-RAM guarantee. Revisit only demonstrated resource issues in the integrated target. Actual ML and
learning benchmark must include all concurrent services and respect existing
internal-memory targets. No speculative SDK/stack migration.

## Current production-profile measurements — 2026-12-07

Installed bbec718, exact candidate b7e0ada31237095798e684a5a9e9d87b4e9bf7bf50a825ebe94c26f7ece67f17. Earlier linked ELF audit at 6991ae8: DRAM data 26296 B + BSS 43448 B; external BSS 45288 B. Do not count dummy/reservation sections as allocated payload. Current nominal measurements: internal free 70011 B, minimum 66475 B, largest 31744 B; PSRAM free 8010768–8010792 B, minimum 7996024 B. Meets >50 KiB steady internal and >25 KiB largest target. Two complete 18-task snapshots, third valid memory/timing header but one interleaved task line; summary parser failed, not device fault. Main 2652/16384 and HTTP server 1596/8192 warnings; wifi_provision 4640/8192, eink_display 2120/6144 in PSRAM. Three configured stack sizes unknown (shelly_ro, wifi, btController). 0/260 loop overruns, max 374246 us. Keep stack sizes and owner boundaries; no speculative migration. Real AP client load, reconnect and under-load margins open. No repeat capture solely to repair summary parser. [Receipt and exact rollback](https://github.com/MichalMatu/bloomml/blob/1f4b52a5c4d160c9453b1bd2ffee3c4aae69212a/.agent/handoffs/BLOOMML_2026-12-07_WIFI_R3_INSTALLED_CHECKPOINT.md).

Installed open AP f451a91: 16,448–20,704 bytes free internal heap during
a 65-second serial capture, no observed joins or DHCP assignments. This is
not proof that RAM is the cause of the failed phone connection.

Audit of the subsequent AP diagnostic candidate: .dram0.bss 78,304 bytes,
.dram0.data 26,168 bytes. Octal PSRAM at 80 MHz; capability-only allocation.
Wi-Fi/lwIP external allocation preference already enabled. NimBLE host
allocation is internal. HTTP assets reside in flash, not DRAM.

| Owner | Baseline | Policy |
|---|---:|---|
| HTTP response | 16,384 B static DRAM | first migration: explicit PSRAM |
| HTTP lifecycle stack | 4,096 B | external-stack candidate |
| E-ink stack | 6,144 B | external-stack candidate |
| HTTP request stack | 8,192 B | retain until callback audit |
| Wi-Fi owner stack | 8,192 B | internal: NVS writes |
| Main/control stack | 16,384 B | internal: control and flash paths |
| E-ink backend object | 4,832 B | audit framebuffer separately |
| Display observer | 3,608 B | audit hot path and synchronization |
| Clay arena / telemetry queue | PSRAM | retain |
| Storage worker | internal | retain flash fallback and SD paths |
| NimBLE / network BSS | internal | SDK external allocation candidate |

Keep DMA descriptors, ISR data, critical control and flash writer stacks
internal. Review stack call chains, cache-off behavior and watermarks before
migration. Qualify changes to malloc preference, internal reserve, NimBLE
and SDK external BSS in the isolated local HTTP profile before widening.

Measure actual ELF section sizes, internal free/min/largest, PSRAM free,
task stack watermarks, AP joins, DHCP, BLE, display and storage concurrently.
Initial target: >50 KiB steady internal free, >25 KiB largest free block.
Do not declare hardware success from compile results alone.

References:
- https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/external-ram.html
- https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-guides/performance/ram-usage.html
- https://esphome.io/components/psram/
- https://github.com/espressif/esp-brookesia/discussions/76

## P2: isolated SDK allocator policy

The local HTTP profile adds a versioned defaults fragment. Ordinary allocations
above 512 bytes prefer PSRAM; smaller allocations prefer internal memory.
A 32 KiB internal reserve favors explicit internal/DMA allocations, but is
not a guarantee of 32 KiB remaining free at runtime. NimBLE host memory and
SDK-supported network BSS placement use external RAM. No task stack moves
in P2. Existing generated sdkconfig requires explicit reconciliation of
the memory keys; the build/flash script checks effective values and refuses
a mismatched configuration. Other profiles are unchanged.

Reference: ESP-IDF 5.5 external RAM and Kconfig documentation. Compare
ELF sections and hardware heap metrics before claiming improvement.

### Measured P1/P2 build result

| Candidate | Internal BSS bytes | Internal DATA bytes | External BSS bytes |
|---|---:|---:|---:|
| AP diagnostic baseline | 78304 | 26168 | 0 |
| P1 explicit HTTP buffer | 61928 | 26168 | 0 |
| P2 SDK allocator policy | 49040 | 26232 | 12888 |

Net static DRAM reduction: 29,200 bytes (28.5 KiB), excluding dynamic
allocator benefits and internal-reserve overhead. All six effective SDK
settings and the architecture gate passed on the isolated build.
No stack migration yet. Establish hardware baseline with P1/P2 before
changing task stacks. Real AP association, DHCP, BLE, physical display,
storage and concurrent flash/cache behavior remain to be verified.

## P3 runtime baseline and first auxiliary stack candidate

Installed 8eeb95e, 105-second passive observation, seven requested status
samples, six complete status summaries. Internal free 87,855–92,147 B,
minimum 86,859 B, largest 31,744 B. PSRAM free 8,054,648–8,055,612 B.
17 tasks captured per status; parser recognized 16 distinct names.
Do not classify the missing task without evidence.

| Task | Configured bytes if known | Minimum free bytes | Disposition |
|---|---:|---:|---|
| main | 16384 | 2932 | internal; no shrink |
| stage27_store | 6144 | 1996 | internal; SD/flash owner |
| wifi_provision | 8192 | 4692 | internal; NVS owner |
| eink_display | 6144 | 1764 | external stack candidate; preserve size |
| local_http | 4096 | 1800 | keep pending listener call-chain audit |
| httpd | 8192 | 7064 | keep until real HTTP load and callbacks tested |
| nimble_host | 4096 | 1560 | internal until SDK path audit |
| esp_timer | 3584 | 3132 | SDK internal; callback timing audit |
| sys_evt | 2304 | 1596 | SDK internal |
| tiT | 3072 | 1464 | SDK network task; retain |
| IDLE0 / IDLE1 | SDK | 700 / 692 | retain |
| ipc0 / ipc1 | SDK | 396 / 532 | retain |
| btController | SDK | 1956 | retain |
| wifi | SDK | 4116 | retain |
| missing parser name | unknown | unknown | open |

The 42 observed loop samples all exceeded the configured 1,000,000 us
budget; maximum 1,472,525 us, control maximum 1,011,059 us, console
maximum 269,566 us. Attribution and earlier baseline comparison are open;
do not claim a PSRAM regression or timing pass. Eleven display refreshes,
zero display failures or panics. AP joins and DHCP assignments remained
zero; real client load not established.

The first stack candidate moves only the 6,144 B e-ink stack in the isolated
local HTTP profile, keeping its TCB, queues and backend internal. Non-DMA
SPI and the renderer do not intentionally write NVS/flash; concurrent
flash/cache behavior remains a hardware admission gate. Other profiles and
stack sizes remain unchanged. Add stack region evidence to status by task
number without altering existing task lines. No device restart in this task.

## Concurrent Wi-Fi association investigation

Installed P1/P2 firmware 8eeb95e: two user-reported phone attempts and
120-second passive capture; zero AP joins, leaves or DHCP assignments.
One Wi-Fi warning was counted, its text was not retained. No observed
allocation failures or panics; internal heap 87,715–92,147 B.
The active AP reports OPEN, channel 1, 100 ms beacon, netif up and DHCP
started. This points to pre-DHCP investigation, not a confirmed root cause.

ESP-IDF v5.5 coexistence guidance lists SoftAP connecting/connected with
BLE as supported but unstable (C1). It recommends separate CPU cores
for the Wi-Fi and Bluetooth protocol stacks. Existing runtime evidence:
Wi-Fi, btController and nimble_host all on core 0; main also on core 0.
The next isolated candidate sets Wi-Fi on core 1 while retaining BLE
controller/host on core 0, BLE sensor sampling, coexistence, AP security
and existing memory settings. No disabling BLE or changing output gates.
Compare installed SDK SoftAP example and effective configuration.
Do not declare association fixed before a real client joins and gets IP.
The P3 display-stack candidate is preserved but not yet installed.
Sources:
- https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/coexist.html
- ESP-IDF installed examples/wifi/getting_started/softAP/main/softap_example_main.c

### P3 candidate build evidence

P3 isolated build: internal BSS 42,904 B, internal DATA 26,232 B,
external BSS 12,888 B. Additional static reduction 6,136 B from P2;
cumulative reduction 35,336 B from AP diagnostic baseline. Actual
external task stack allocation and concurrent flash/cache behavior
remain hardware acceptance gates. ESP-IDF 5.5.4 example comparison
and SDK core-1 Wi-Fi configuration build passed; BLE controller and
host remain on core 0, coexistence enabled. This combined candidate
cannot independently establish causation for any association improvement.
No phone association success has been observed yet.

## Installed P3 and application audit continuation

Exact f4c6297 installed and verified on the designated isolated N8R8 board.
17/17 tasks identified: e-ink stack in PSRAM, all other observed stacks
internal; Wi-Fi core 1, BLE controller and host core 0. Free internal
94,031–98,287 B, minimum 92,999 B, largest 31,744 B. PSRAM free
8,049,464 B. Zero observed panics or display failures during postboot
observation. Concurrent flash/cache behavior and real phone association
remain unqualified. The 90-second subsequent sensor audit found valid
fresh TP357 and Xiaomi samples, absent SCD41 samples, RTC read failures,
and all selected IPO environmental signals invalid. Control-cycle maximum
1,002,313 us and loop maximum 2,002,403 us. GPIO configuration uses
I2C SDA 21/SCL 38 without overlap with configured display, keys, or SD.

Source audit: composite provider returned before sampling environmental
inputs when RTC/schedule was invalid; display projected SCD41 only.
RTC and Sensirion bus transfers allowed 1000 ms per transfer. Candidate
samples environmental sources independently while still rejecting invalid
control context, limits RTC read and Sensirion transfer timeouts to 50 ms
without changing sensor command settling delays, and displays fresh TP357
temperature/humidity as a labelled read-only fallback. CO2, SCD41 and
RTC warning truth remains unchanged. Stale BLE fallback rejected.
Targeted CTest: composite, SCD41 recovery, display observer and presenter
all passed; Python SCD41 startup policy 3/3 passed; architecture and
isolated firmware build passed. No claim of repaired I2C electrical bus
or Wi-Fi association. Hardware acceptance remains pending.

Next gates:
- Verify exact installed image, environmental selections, rendered source
  labels, loop timing and RTC/SCD41 bus error classification.
- Diagnose I2C startup probe results and bus/device availability; do not
  change board pins or fabricate clock or sensor values.
- Wi-Fi: verify actual association/DHCP/HTTP; compare official SoftAP
  behavior and measured BLE scan duty cycle. Retain BLE safety input.
- Memory: audit remaining static objects, CPU-only framebuffer, queues,
  dynamic allocation ownership and IRAM/DMA constraints. Test coexistence
  and flash/cache activity before final admission. No real outputs/RF.

### I2C regression isolation

Installed exact 03a5ce1: 67 measured cycles, zero budget overruns,
loop maximum 381,653 us versus prior 2,002,403 us; control maximum
51,941 us versus prior 1,002,313 us. Both boot probes return
ESP_ERR_TIMEOUT before Wi-Fi startup. SCD41 zero samples, RTC zero
successful reads, BLE TP357 and Xiaomi fresh, SD mounted. IPO selected
signals still invalid; inspect the control-loop latched path independently.
Physical display refreshed without reported errors, but fallback text
was not independently observed by an operator. Internal free
93,675–98,255 B, minimum 92,643 B, largest 31,744 B; no observed panic.

Historical d10d5491eb4d0df9627fa37a219fbaa66228eb0c (Dec 3) had
documented 1800 s stability and trusted RTC / fresh sensor evidence.
The bus driver and board configuration are unchanged between that
baseline and 03a5ce1. No cached image containing the historical SHA
was found in the enumerated build directories. Do not equate lack of
a cached binary with lack of source history. The cause of the I2C
failure is not yet isolated. Add read-only line-level and probe
diagnostics, retaining the existing pins, timing and transaction
sequence. Candidate build and architecture checks passed; no new
hardware evidence yet. Wi-Fi association, remaining memory audit,
IPO observation and concurrent peripheral qualification remain open.

### Controlled I2C and Wi-Fi follow-up

Exact f9f9121 hardware A/B: both the local HTTP/PSRAM profile and
the isolated non-network CAPS_ALLOC profile timed out on 0x62 and
0x68. The latter had 178,996–183,348 B internal free. A rebuild of
historical d10d549 source with storage disabled also timed out on both
addresses; no claim of byte-identical historical firmware. Its 14/14
loop overruns contrast with 0/30 on restored f9f9121. Qualified HTTP
firmware was restored after each test. Operator-authorized NVS-only
erase completed; both I2C probes still timed out. Clean-NVS observation:
0/78 loop overruns, internal free 94,651–98,907 B, largest 31,744 B,
no panic, BLE fresh, SD mounted, AP/DHCP up, no joined client.
IPO role validity varied between boots; do not close observation audit.
A complete removal of power from MCU and sensors remains an operator
check; no pin changes or hardware fault diagnosis asserted.

With recovered internal headroom, qualify the default ESP-IDF
Wi-Fi receive buffer settings in local HTTP only (16 static, 32 dynamic,
16 RX BA window versus 8/16/6). Keep PSRAM policy, AP security policy,
BLE sensor safety and all real-output locks unchanged. Architecture and
candidate build passed; real association and memory cost require hardware
measurement. Remaining framebuffer 4,736 B is CPU/SPI non-DMA candidate,
not migrated yet. Explicit task-stack size reporting, dynamic allocation
audit, IRAM/DMA ownership and concurrent stress remain open.

### P4 — framebuffer placement

Local HTTP 37ed490 hardware: default Wi-Fi RX policy consumed approximately
13,444 B additional internal memory compared with clean-NVS f9f9121.
Free internal 81,207–85,467 B; minimum 80,175 B; largest block 31,744 B.
67 observed loop cycles, zero overruns; BLE, SD and display operational;
AP/DHCP up, zero recorded associations. Both I2C addresses still TIMEOUT.
A later passive observation recorded three startup sequences without panic;
reset cause remains unclassified. Phone association and sensor cold-power
check remain open.

P4 candidate retains one statically allocated 4,736 B framebuffer at the
composition owner, borrowed by the SSD1680 backend for its full lifetime.
Only local HTTP places the buffer in EXT_RAM_BSS_ATTR; other profiles retain
internal placement. Backend and SPI configuration remain unchanged except
for explicit storage reference; 64-byte transfer chunks use non-DMA SPI.
The linker placed the buffer at .ext_ram.bss, size 0x1280, while the
backend remains .dram0.bss (0x64). Startup checks actual external placement
before starting the display worker. Architecture and candidate build passed.
Hardware full/partial refresh, concurrent flash/cache behavior, real HTTP
traffic and net runtime heap delta remain to be qualified.

### P4 hardware and P5–P7 inventory

8967077: physical framebuffer placement confirmed in PSRAM, 4,736 B.
Internal free 85,939–90,195 B (4,732 B more than initial 37ed490
observation; 4,728 B more than subsequent passive observation).
Minimum 84,907 B, largest block 31,744 B. Five successful display
refreshes, no panic, 0/67 loop overruns. BLE and SD operational,
AP/DHCP up, association not confirmed. Both I2C probes still TIMEOUT.
Previous breadcrumb reset_reason=0 does not establish current reset cause.
Concurrent HTTP/flash/display stress remains open.

P5 source allocation inventory and exact ELF section ownership completed.
Largest internal static owners: io_owner 7416 B, output_owner 4336 B,
display_service 3760 B, display_observer 3640 B, persistence_owner 3136 B,
ipo_activation 3120 B, input_registry 2088 B. IRAM text 0x2139b B;
retain cache-safe SDK functions, DMA buffers and internal stacks of
flash/NVS writers. Do not move composite owners without call-chain audit.
ESP-IDF heap task tracking remains disabled in normal firmware; SDK
warns about allocation/free while scheduler suspended. Use separately
qualified diagnostic build only, with overhead explicitly measured.
Dynamic per-task measured allocation attribution remains open.

Stack diagnostics candidate centralizes local HTTP lifecycle (4096 B),
HTTP server (8192 B), Wi-Fi provisioning (8192 B), uses existing display
and storage owner constants, and reports SDK IPC, idle, timer and TCP/IP
configured sizes. Closed-source Wi-Fi and BT controller sizes remain
unknown. No stack size reduction; all 17 tasks were captured on 8967077.
Runtime reporting and under-load margins require confirmation.

### P5 — stack diagnostics hardware and isolated allocation tracking

265f745 installed: 17/17 tasks captured, 15 configured sizes verified;
Wi-Fi and BT controller remain unknown. Internal free 85,939–90,195 B,
minimum 84,907 B, largest 31,744 B; no measurable heap regression.
Main stack 16,384 B with 2,804 B HWM remains warning; do not reduce it.
No panic, 0/67 loop overruns, three display refreshes. Association
and I2C faults remain open; real HTTP load not yet qualified.

Separate build/idf-local-http-heap-tracking compiled with
CONFIG_HEAP_TASK_TRACKING=y and deleted task tracking disabled.
No changes to other SDK settings, partition table, RF/output locks.
Prepublication candidate size 1,621,824 B versus 1,618,160 B;
IRAM text increased 1,764 B, internal BSS 104 B. Dynamic overhead
not measured. Normal build excludes the diagnostic code entirely.
SDK warns against allocation/free while scheduler suspended; a lab
image must be qualified separately with exact rollback before flash.
Snapshot allocation and collection are separate SDK calls; successful
collection may truncate due to concurrent allocations. Report capacities,
captured counts and unproven completeness; compare repeated snapshots.
Attribution is to the allocating task, not necessarily logical owner;
static buffers and SDK tracking bookkeeping are not included in totals.
No diagnostic image installed at this point.

### P5 hardware attribution and P8 display observer

e553e7a diagnostic/normal hardware A/B completed and normal image restored.
Two identical diagnostic snapshots: 15 allocator entries, 28 heap entries,
501 blocks, no reported metadata allocation errors. Completeness remains
unproven; allocating task does not imply final owner. Main attributed
89,556 B internal, Wi-Fi 58,316 B, IPC0 31,000 B, Wi-Fi provisioning
20,056 B, local HTTP 9,688 B, BT controller 7,672 B. Do not treat IPC
attribution as relocatable IPC stack memory.

Normal free internal 85,939 B vs diagnostic 77,531 B at AP observation;
PSRAM free 8,044,732 B vs 8,031,372 B. Largest internal block 31,744 B
vs 31,736 B. Maximum loop time 381,443 vs 531,704 us; both 0/67
overruns, no panic. Diagnostic instrumentation stays disabled normally.
Both images retained output/RF locks. AP/DHCP up, zero associations,
both I2C devices TIMEOUT. Concurrent real HTTP/NVS/display load pending.

P8 moves only the main-owner read-only display presentation observer,
3,640 B, to static external BSS for local HTTP. Worker receives frame
copies; queue controls, TCB, output authority, storage and button ISR
state remain internal. Candidate linker confirms observer .ext_ram.bss
0xe38 and display service .dram0.bss 0xeb0. Framebuffer remains external.
Startup verifies external placement before enabling the display.
Candidate compilation and architecture passed; hardware qualification
and actual runtime heap delta remain pending. Wi-Fi RX/TX policy unchanged.

### P8 hardware confirmation and presentation state split

d7b90d7 installed and verified: observer external 3,640 B; framebuffer
external 4,736 B; display stack external 6,144 B. Internal free
89,575–93,831 B, minimum 88,543 B, largest 31,744 B. Matched AP
observation gains 3,636 B versus e553e7a. 17/17 tasks captured,
three physical display refreshes, no display errors/panic, 0/67 loop
overruns. Raw BLE readings available, both I2C probes TIMEOUT, no
AP associations. Output/RF authority remains locked.

Next split moves DisplayAsyncTransaction and last physical page model
into a separately owned 1,780 B static presentation aggregate.
Main owns the transaction; display worker owns the last physical model.
No new shared mutation, queue protocol, allocation, or output authority.
Queue payload storage remains internal because FreeRTOS copies it within
critical sections. TCB and queue controls remain internal. Candidate
linker confirms service reduction 3,760 to 1,984 B (1,776 B recovered)
and presentation .ext_ram.bss 0x6f4. Observer and framebuffer stay
external. Runtime checks placement before enabling display.
Candidate build and architecture gate passed; hardware verification
and concurrent flash/HTTP load qualification remain pending.
