# BloomML — handoff do następnego czatu (2026-12-04)

## Latest resume point — native socket owner and HTTP handoff (2026-12-04)

This section supersedes earlier software resume points. Exact receipts on
main, all clean:
- a3dd1c6: dispatch lease, 9 host suites + locked ESP32 build.
- a9f2711: correlated relay readback, 9 host suites.
- 65c884f: exact request cancellation, 10 host suites.
- 48f9619: unassigned Shelly commissioning, 10 host suites.
- 8a95c4f: explicit RF/Shelly binding, 12 host suites + locked ESP32 build,
  70% nominal app partition free.
- 3dc3251: serialized SocketMaintenanceBridge, 12 host suites.
- 3e9287a: readiness projection, 12 host suites.
- 144eb25: bounded SocketHttpMailbox, one selected host suite.
All selected architecture/format gates passed after formatting corrections.
See NATIVE_ADMIN.md for receipt IDs and limits. Session epoch rotation and
bridge revocation passed two targeted host suites at 7c726fa. The next
slice publishes session admission metadata and composes HTTP/owner polling;
qualified at 40194a2: two targeted host suites, format and architecture.
Unique native server admission passed three host suites and locked ESP32
compile at f30194b. EspHttpsServer compiled at 74a21c6; concrete HTTP handler and session
cookie qualified at 290a7d2; browser login/logout passed seven tests at
f81246c (201862-byte package). Immutable firmware assets added next;
linked assets qualified at 29ea951 (8/8 Python, all eight payloads in image,
65% partition free). EspNativeAdmin compiled at 620504d. Optional
coordinator hooks and explicit link probe qualified at 20510fd (61% app
partition free). Shared Shelly commissioning configuration and optional
async owner injection qualified at 6234ea6 (2 host suites, locked build).
Shared RPC token sequencer qualified at ac54f75 (host/locked compile).
Shared read-only commissioning probe qualified at 39ae7e8; idle evidence
revocation passed at 208b908; evidence-gated transport qualified at
18373fd; native relay projection at c0cff8a; explicit read-only refresh
sweep at fa2c0ce (3 host suites and locked ESP32 build). Separate
compile-only isolated commissioning boot profile qualified at 8d5d9de.
Shared native inventory binding qualified at 7c43396 (3 host suites,
isolated build). Volatile password enrollment qualified at 64d5f62.
Dedicated server task and live trust reader qualified at 0ae2ac4.
Clock evidence connected to native admission and qualified at 002df8d.
Isolated runtime composition accepts explicit local material; default null,
no live provider, qualified compile/link at 145f559 (64% flash free,
104113 bytes linker DIRAM remaining). SDK wall-clock synchronization and the full embedded image qualified at
568d2d9 (3 host suites, format, five architecture gates, 8/8 assets,
201862 bytes assets, 60% app partition free). DIRAM linker remainder
104105 bytes is not runtime heap. Receipt
la-bloomml-native-full-image-clock-check-20261204-v2.

Private USB material decoder qualified at 8825235 (host/architecture).
One-shot bounded receiver qualified at 47fd633 (host/architecture).
Read-only probe separation qualified at e0883c6 (2 host suites, isolated build).
Canonical HTTPS private IPv4 origin and pre-listener TLS identity checks added;
origin regression and SDK compile qualified at 7189455. Actual TLS
certificate behavior remains untested. Live station IPv4 binding added;
qualified at b56aa91 (3 host suites, isolated compile).
Asset-equipped isolated boot provider qualified at 98efb76 (full linked
image and 8/8 assets; 60% app partition free; linker DIRAM 97377 bytes).
Local operator sender qualified at 073a575 (8 Python tests and Ruff,
receipt la-bloomml-native-bootstrap-sender-check-20261204-v1).
Production certificate validator extracted and executed against host mbedTLS
at the same SHA: six synthetic cases PASS (valid identity, wrong IP SAN,
wrong private key, expired certificate, truncated DER, invalid origin).
Receipt la-bloomml-native-sdk-identity-runtime-check-20261204-v1.
SOFTWARE QUALIFIED / HARDWARE HOLD. Await explicit operator approval and
presence for the isolated read-only acceptance window. Before flashing,
confirm exact test ESP32-S3, exclusive correct USB port, physical loads
disconnected or otherwise secured, and available local identity/inventory.
Use an operator-selected private IPv4 (DHCP reservation if necessary),
trusted certificate and local hidden password; do not collect secrets
via chat or agent logs. No flash until these conditions are met.
Acceptance: boot provisioning, private Wi-Fi setup, HTTPS/login/status,
read-only Shelly identity and relay evidence, denial of Set, heap/stack
and latency measurements. Do not enter maintenance or activate ML/IPO.
Host fixtures do not prove ESP32 TLS, serial transport, or actual hardware
behavior. No automatic retries or new software scope without evidence. Real credentials never enter
GitHub or task receipts. Ordinary app_main remains null outside the explicit
asset-equipped commissioning profile. No switching authority in first build.
Do not treat the compile-qualified image as flash-ready.
First native session must be read-only; any flash or physical switching
requires a separately authorized operator-present window. On native
hardware measure runtime heap/stack, login and TLS timing before any
socket write. No real listener or flash yet. Do not
invent target identities or claim RF physical feedback. Installed firmware
594a703 unchanged; H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED,
ML Shadow. No real output commands, secret exposure, or repeated rollback
attempts. Continue safe software only; do not repeat unrelated passed gates.

## Latest resume point — native socket integration reaudit (2026-12-04)

This section supersedes earlier software resume points. Exact source
44134fd4d066c68371fa342906e383ed05285e9e passed the Local Agent
la-bloomml-native-admin-reaudit-20261204-v1 (exit 0, clean tree):
25 selected host suites, 15 Python tests, 124 web tests, typecheck,
lint, architecture/format, native admin build and packaging (201138
bytes), locked ESP32 HTTPS compile-only image (70% app partition free).
Readiness loss revokes queued socket requests and requires draining
taken requests without reporting success even if readiness returns.

Next priority is physical socket identification software, not additional
authentication features. Resolve inventory capacity versus the seven-role
maintenance policy and the Shelly RPC scheduling gap before native wiring.
See the final integration constraints in NATIVE_ADMIN.md. No live listener,
flash, real switch commands or automation admission. Installed firmware
remains 594a703; H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED,
ML Shadow. Keep one local HTTPS password and operator-present trust bootstrap.
Do not repeat unrelated passed gates or the waived rollback backup.

## Latest resume point — native integration decision (2026-12-04)

This section supersedes all earlier resume instructions, especially
the retired temporary Sockets/Web Serial workflow and older installed
firmware statements. Start from fresh main HEAD and read AGENTS.md,
the current documentation and [NATIVE_ADMIN.md](NATIVE_ADMIN.md).
The installed firmware remains the locked 594a703 candidate; no newer
build has been flashed. A0 complete, A1 software snapshot PASS, A2
compile-only HTTPS profile PASS at aa76afc, A4 Shelly diagnostics
software PASS, A3 offline browser and 199804-byte packaged assets PASS.
No live HTTPS listener, deployed assets, working Shelly readback, or
profile activation. Local Agent terminal receipt
la-bloomml-native-https-compile-gate-20261204-v1 completed exit 0.

Next: operator selected HTTPS with browser-trusted device identity and
one unique local password, no client certificates or account system.
Implement the minimal bounded authentication and trust bootstrap;
qualify protected native route, wire decoding and asset embedding.
Native tests require explicit target inventory and an operator-present
locked hardware window. Do not send secrets into tasks or receipts,
flash an unapproved image, restore the temporary USB UI, repeat
previously passed unrelated tests, or retry old firmware backup.
H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED, ML Shadow.
The earlier read-only installation approval does not grant authority
to install a new candidate or activate physical outputs.

## Current direction — native HTTP administration

The operator approved replacing the temporary browser USB panel with an
ESP32-hosted admin panel and versioned API. Follow [NATIVE_ADMIN.md](NATIVE_ADMIN.md).
The operator reports Wi-Fi association, but the subsequent Shelly probe
returned Failed. The previous Web Serial panel/preview directions are
historical and superseded. Do not reopen that workflow. Keep the installed
firmware unchanged during source cleanup. H1/H2/H3 and output authority
remain unchanged. A secure Wi-Fi bootstrap replacement is still required.

## Operator decision — exact rollback waived (2026-12-03)

The operator explicitly directed us to stop old-firmware backup attempts and proceed. The original binary was not recovered; do not claim exact rollback is available. The read-only linked candidate may be installed on the previously identified ESP32-S3 only, after validating its preserved SHA-256, disabled physical-output/RF flags and existing factory partition layout. Install the application partition only, without modifying bootloader, partition table, NVS or telemetry. Keep H1/H2/H3 and real output authority closed. Do not send Wi-Fi credentials or switch any receiver as part of this installation. A recovery build from source is not an exact rollback. No further old-application backup attempts.

## Current autonomous execution rule — 2026-12-03

The operator explicitly directs that waiting for consent must not block software development. Continue safe coding, audits, tests, documentation and Git synchronization autonomously; isolate any blocked hardware gate and continue independent work. Do not repeatedly request approval for already authorized operations. The operator approved the read-only rollback-image recovery and associated restart of the designated ESP32-S3 on the previously authorized port, at 115200 baud. This approval does not grant automatic output authority, bypass H1/H2/H3, or authorize unrelated hardware or destructive storage operations.

The linked read-only Shelly candidate at source SHA `594a703946f4376ac2b12f3fbcdf08c5c2268342` passed the full build, with physical automation and RF disabled. Its preserved application is 1429120 bytes, SHA-256 `06517ad88035d6d2c953f503eca77b4abed51f21da41657164924413855211ca`. The candidate is installed and the application write hash was verified. The exact old binary was not recovered; the operator waived further rollback attempts. Do not retry recovery. The installed read-only firmware remains locked. See [Shelly integration checkpoint](checkpoints/2026-12-03-shelly-transport-integration.md). Do not publish raw flash reads or credentials. All new code and project documentation are in English.

## Current resume point — local network diagnostics (2026-12-03)

This section supersedes earlier firmware and network status below. Installed firmware: `594a703946f4376ac2b12f3fbcdf08c5c2268342`, automatic physical outputs and RF disabled. App-only installation and passive startup-aware health capture passed. Native USB private ingress rejected a synthetic invalid frame without echo. It is one-shot per boot; do not send real credentials through agent tasks, logs, or chat. Opening a serial port may reset the board; check firmware and boot identity. Use the existing Sockets page to enter credentials locally.

Web code at `89369f995e3c3c9c39463a4d10c15e793eca4bc8`: 15 targeted tests, typecheck, lint and production build passed. Actual installed-board transcripts passed both web parser contract tests. Real Wi-Fi association, ESP32 HTTP exchanges, coexistence under network load and native browser commissioning remain unqualified. Read-only Shelly probe is one explicit channel per boot, with a ten-second result lifetime. No relay switching is admitted. No exact rollback artifact exists.

The localhost preview asset check passed, but the Local Agent rejected the detached server as a background process leak (exit 126). Do not bypass that process boundary or claim the server is running. The preserved preview files may be served in a foreground operator-owned terminal: `python3 "$HOME/bloomml-sockets-local-preview-20261203-v1/serve.py"`, then open `http://127.0.0.1:4178/bloomml/sockets` on that Mac. No remote server binding. Local entry is required for Wi-Fi credentials; continue independent software tasks without asking for them. See the Shelly integration checkpoint for exact evidence and remaining gates.

## Zweryfikowany punkt wznowienia

**Aktualny closeout Test Lab:** konsolidacja cdb2587, 8/8 host + 9/9 Python + 2/2 Stage13 PASS. TL06 SD prefix (25 próbek) i crosscheck 843/843 PASS, bez pełnego replay. TL07 inference CLOSED_SCOPED. Zobacz końcowe sekcje [TEST_LAB.md](TEST_LAB.md). Pozostałe warunki: dostęp do niezależnego Shelly (GET), pełna tożsamość kontekstu i ścieżka replay, osobna kwalifikacja jakości ML, fizyczne H1 stale/invalid, LampSafety i ACK, operator-owned NVS. Nie powtarzać nominalnych testów i nie budować ponownie bez celowej regresji. H2/H3 NOT ADMITTED, gate closed.

**Najnowszy etap Test Lab:** [TEST_LAB.md](TEST_LAB.md), sekcja TL07 native result. Aktualnie wgrany firmware a1552f425cecaa941532d1251d8b2b4ca387038a, dokładne bloby opublikowane w 465310e; 12 wektorów/72 wyniki zgodne na ESP32-S3, max delta 2.38418579e-7; 281 inferencji/300 s, 0 błędów, mean 356 us, max 1090 us. TL07 CLOSED_SCOPED w zakresie inferencji, nie jakości sterowania. SCD41 rearm host red/green PASS, sprzęt nominalny PASS, awarii fizycznej nie wymuszano. Nie powtarzaj zaliczonych testów. Następny etap TL06: kopiowanie logu SD tylko odczyt, rozpoznanie Shelly tylko GET, jawne granice replay. H1 PARTIAL, H2/H3 NOT ADMITTED, NVS operator-owned SKIPPED. Wyjścia zablokowane; ML wyłącznie Shadow.

**Aktualizacja 2026-12-03:** [checkpoint zamknięcia M06](checkpoints/2026-12-03-bloomml-m06-software-integration.md) ma pierwszeństwo przed historycznymi baseline M05 i odzyskania M06. Odczytaj świeży HEAD; M01–M06 CLOSED_SCOPED. Nie powtarzaj zaliczonych testów. H1 wznowiony, PARTIAL. Najnowszy [checkpoint i plan nocny](checkpoints/2026-12-03-bloomml-night-handoff.md) ma pierwszeństwo przed historycznymi wpisami.

- Repozytorium `MichalMatu/bloomml`; jedyna gałąź kodu `main`.
- Baseline przed synchronizacją handoffu: `199fa0d43909ef41403f8a5b4164130b5662a59a`. Zakwalifikowany kod M05: `2a3555a77308f55831fe85b74b2ae2fc5898d32a`. Różnica dotyczy wyłącznie dokumentów.
- M01–M05 **CLOSED_SCOPED**, M06 **CLOSED_SCOPED** — host/fake integration and final regression PASS. [Current checkpoint](checkpoints/2026-12-03-bloomml-m06-software-integration.md). [M01](checkpoints/2026-11-28-bloomml-m01-mvp-skeleton-audit.md), [M02](checkpoints/2026-11-28-bloomml-m02-ipo-separation.md), [M03](checkpoints/2026-11-28-bloomml-m03-configurable-inputs.md), [M04](checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md), [M05](checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md).
- Terminalny wynik `agent-control:.agent/results/la-bloomml-m05-final-qualification-20261128-v1.json`: DONE, exit 0, publikacja potwierdzona. Host 62/62, web 117/117 (typecheck/lint/build), Python 13/13, 2560 przypadków decyzji Rule, trzy bramki architektury, build CrowPanel PASS; 79% wolnej partycji. Wyniki dotyczą zakwalifikowanego kodu, nie sprzętu.
- Daemon IDLE, brak zadań bez wyniku; czysty izolowany checkout potwierdzony w terminalnym raporcie M05. Bieżący fizyczny checkout zarządzanego agenta nie był ponownie badany — sprawdź przed lokalnym zapisem.
- Biblioteka procedur `MichalMatu/local-agent`, `main/skills`, SHA użyty przy handoffie `9fd7c7ac439a93926cc0bbb202741bcd8e70e06f`. Polecenia krótkie zgodnie z `skills/CHAT_BOOTSTRAP.md`; zawsze odczytaj aktualny HEAD biblioteki.
- Audyt zakresu M05: istniejący Process, przenośny Rule, profil wire v2 z odczytem v1, obserwator telemetrii; brak zmian w poddrzewie Output i transakcji aktywacji. Ocena wentylacji jest heurystyką; powtórzone kryteria diagnostyki i decyzji (`ClimatePolicy.cpp`, okolice 105–184 i 325–405) to punkt kontroli spójności w M06, nie dowód fizycznej skuteczności. Brak nowych pomiarów kosztu stosu/czasu cyklu; sprawdzić w osobnej kwalifikacji. Konflikt intentów nie dowodzi fizycznej blokady przy dwell/nieznanym stanie.

## Preflight nowej sesji

1. Odczytaj aktualny HEAD `main` i `agent-control:.agent/status/daemon.json`, kolejkę zadań i wyniki. Nie zakładaj SHA handoffu jako aktualnego.
2. Przeczytaj `AGENTS.md`, `docs/README.md`, `docs/CURRENT_STATUS.md`, `docs/CONFIGURATION_FLOW.md`, `docs/PRODUCT_DIRECTION.md`, `docs/ARCHITECTURE.md`, `docs/PROJECT_ROADMAP.md`, niniejszy dokument i checkpointy M01–M05.
3. Tryb GitHub Connector + Local Agent/Chat Bridge. Mac binding `815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5`; `work_branch=main`, `resources=[]`. Zweryfikuj czystość i właściwy host przed zmianami. Nie powtarzaj zaliczonych prac bez regresji.
4. M06 zamknięty w zakresie software. H1 kontynuuj zgodnie z najnowszym checkpointem; przy nieobecnym operatorze wyłącznie pasywny pomiar, niezależnie odłączone/wyłączone obciążenia i bez aktywacji RF.

## Historyczny zakres akceptacji M06 — zamknięty (software)

Cel: użytkownik opisuje wyposażenie i cele klimatu, system przetwarza je przez jeden istniejący przepływ IPO. Weryfikacja software nie nadaje uprawnień fizycznych.

- Prześledź kontrakt: DeviceProfile v2 / JSON / graf / selekcja pomiarów / plan wyposażenia / cele dzień-noc / Process / OutputSupervisor / obserwator. Usuń sprzeczne źródła konfiguracji i potwierdź, że walidator browser oraz firmware rozróżniają poprawny draft, kompatybilność board i gotowość do wykonania.
- Zbuduj brakujące połączenia wyłącznie w istniejącej architekturze, z host/fake ścieżką end-to-end od profilu do decyzji i symulowanego wykonania. Nie buduj równoległego kontrolera ani drugiej transakcji. Mint pozostaje jedynym profilem startowym produkcji.
- Sprawdź warianty wyposażenia, priorytety/fallback czujników, CO₂ dzień/noc, brak urządzeń, zero wyjść, konflikty, nieprawidłowe profile, błędy transportu, spójność statusu i zgodność persistence v1/v2. Nie utożsamiaj żądania, wykonania transportowego i fizycznej obserwacji.
- Ujednolić minimalną ścieżkę konfiguratora, bez sugerowania dostępności fizycznego apply. Większy redesign UX, nowe transporty i ML/MPC poza M06.
- Etapy małe, odwracalne; pełna regresja host, Python parity, web, trzy guardy architektury i build CrowPanel dla zmian kodu. Zapisz exact SHA, dowody, checkpoint i status CLOSED_SCOPED/BLOCKED. Nie przechodź automatycznie do kwalifikacji sprzętowej.

## Bieżące H1 — 2026-12-03

[Checkpoint sprzętowy](checkpoints/2026-12-03-bloomml-h1-sd-freshness.md): H1 wznowiony, fake-locked firmware `d10d549`, SD włożona. Zwykły start z kartą i ścisła bramka SD/świeżości PASS; rozszerzony 1800 s PASS (175 rekordów, 203 zapisy SD). Następne: kontrolowana kwalifikacja stale/invalid, termika, niezależne potwierdzenie RF. Nie powtarzać zamkniętego M06 ani zablokowanego native NVS.

## Niezależne, odroczone bramki sprzętowe

H0 historycznie PASS, H1 PARTIAL, H2/H3 NOT ADMITTED. [Checkpoint fizyczny](checkpoints/2026-11-27-bloomml-hardware-progress.md). Ostatni test fizyczny `d10d549` fake-locked. Native NVS/recovery SKIPPED — TOOL BLOCK, operator-owned local follow-up; nie ponawiaj zablokowanej próby. Brak/stale/invalid, termika i ACK odbiorników niezaliczone; SD i 30-minutowa stabilność PASS. H2 supervisor-owned quiesce/emergency-lock, H3 uwierzytelniony preview/activate/status/rollback dopiero po osobnej kwalifikacji. H4 real-data calibration i shadow później.

Bez flashowania, operacji sprzętowych ani otwierania `ClosedIpoActivationGate` w M06. Dla osobno autoryzowanego sprzętowego etapu: wyłącznie port `/dev/cu.usbserial-130`, po świeżym potwierdzeniu izolacji; nie używać portu 10, 1120 wymaga osobnej zgody. RF TX nie jest fizycznym ACK. LampSafety niezależny: trip ≥28°C, recovery ≤26°C przez 10 minut. Rule autorytatywny, OutputSupervisor jedyny normalny właściciel wyjść, brak auto-apply NVS, ML/MPC Shadow.

**Bez Codex, Work, GitHub Actions, nowych gałęzi i force-push.** `agent-control` tylko zadania/wyniki; `gh-pages` tylko publikacja. Nie usuwaj historycznych dowodów.
