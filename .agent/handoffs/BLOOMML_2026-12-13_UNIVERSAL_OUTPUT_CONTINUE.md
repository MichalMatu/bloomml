# BloomML — Universal Output Integration continuation

Status: OPEN; host-qualified increment, full publication gate RUNNING at handoff. No physical commands dispatched in this continuation.

## Confirmed
- Original 18 modified/untracked paths preserved without reset, with byte-for-byte independent copy in build/bloomml-universal-output-preserve-20261213-v2/sources. Manifest SHA256 d9a8607fd224e0206a3e0e0566a1156a1a6aafb091495fb469c1b9d6f3e42cde.
- Prior UX-R04 and bounded Shelly inventory acceptance retained.
- Neutral Shelly IPv4/channel locator parser and projection from existing ConfiguredOutputEquipment into existing commissioning config: 2/2 focused integration packages PASS.
- Existing OutputSupervisorExecutor opt-in async path: single-flight, fresh resolution, per-endpoint revision, lifecycle/config generation, correlated completion, dwell at completion, uncertain cancellation lock; legacy RF synchronous path preserved. Executor/sink 2/2 PASS.
- Existing Shelly RPC adapter and probe integration with supervisor via scripted network port: 2/2 PASS; maintenance remains default. No actual RPC switching.
- Gen4 physical identity material not recovered from scoped retained artifacts; do not infer IP/MAC/channel assignments. Not an obstacle to other host work.
- Evidence: [preserve](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-universal-output-preserve-20261213-v2.json), [bindings](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-universal-output-bindings-20261213-v1.json), [executor](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-universal-output-async-supervisor-20261213-v1.json), [adapter](https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-universal-output-shelly-adapter-20261213-v1.json).

## Current publication
Local Agent task bloomml-universal-output-publication-20261213-v1, creation commit 55e657a8bd57c08eb42cd67e12f68c8923196bd1. Full exact-source pre-push gate; 31 explicit paths, prior sources independently preserved, no skips. Last observed active heartbeat, remote main last verified 9a542730a3e6a41bf1178b4f548f89683fe84300. Do not equate submission/heartbeat with PASS. First inspect terminal result, GitHub main and local worktree. Do not rerun or reset while task active. If gate fails, fix only concrete failure, retain prior changes and requalify exact source. No physical work in this task.

## Installed baseline / physical limits
Last verified installed source 9a542730a3e6a41bf1178b4f548f89683fe84300, image SHA256 5901dacf75a21ac9afc9e2276610f682d671b252d9353bc81e9b461afb91a783. Prior guarded install receipt hash cb2d35aa3c835bdb31c4bc3ea630fb6442595733cc45c315b27cd41645b0c3e9. Preserve image as exact next rollback; old rollback f902e500040a23864f3447430501e20a2ca546f35bdfdd68aeb8737b01f40691 also retained. Only /dev/cu.usbserial-110 at 115200. Keep Rule authoritative, ML Shadow, IPO CLOSED, real output authority locked. No V3 NVS write. No change of physical state attempted. Prior two Gen3 read-only evidence is historical and does not prove isolation.

## Next execution, not a new audit
1. Consume publication terminal result, verify 16/16 exact quality stages and remote SHA. Build exact native-admin package and locked ESP32 candidate from published source using existing guarded workflow, unchanged sdkconfig/partition/model and preserved private two-channel diagnostic header (hash 1746dc509b1040ad63da10d4292259e229336a72c7a8922dd30ba67718c7f070). If admitted, guarded app-only installation with exact prior image rollback and post-boot read-only checks. Do not flash or enqueue physical actions on incomplete evidence.
2. Complete real runtime wiring in existing RuntimeOutputOwner, ClimateOutputSupervisorSink and OutputLifecycleExecutor: async pending is not failure or physical completion, lifecycle/safety changes must invalidate pending safely before other ownership, preserve readback truth and dwell. Coordinator must distinguish pending from fault; test failures/uncertain cancellation and RF regression. Then integrate real neutral profile application with existing lifecycle, no V3 NVS write.
3. HTTP-only owner command ingress: reuse existing physical approval / OwnerOutputMailbox with actual command-bound authorization, session epoch alone is not authentication. Keep browser UI honest and locked until production transport qualified. No second supervisor or registry.
4. Gen4 only via verified identity recovery and confirmed isolated empty sockets. Physical qualification bounded with explicit readback, failure handling and rollback; never toggle infrastructure or unverified devices. Do not assume 0 W proves isolation.
5. Exact qualification and publication of each material change. Preserve old accepted test evidence, avoid redundant campaigns.

Owner's existing authorizations remain valid; no new decision required merely for continuing safe host scope. No claim of complete product or completed hardware deployment. No pending physical task scheduled.
