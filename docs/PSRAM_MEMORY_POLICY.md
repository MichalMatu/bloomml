# N8R8 memory audit — 2026-12-05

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
