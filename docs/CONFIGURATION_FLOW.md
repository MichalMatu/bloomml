# BloomML — target configuration and current IPO v2 compatibility

**2026-12-13 native candidate:** one browser draft spans Dashboard Targets, Input, Output and Settings. New/reset native drafts can contain zero devices; strict default v2/firmware admission remains unchanged, and an empty native draft cannot be applied. New output roles derive supported routes from existing enabled non-planned catalog processes; imported explicit incompatible links are never silently removed. The legacy graph editor remains separate. Live active targets, observations, stored generation and browser draft are distinct; no production activation endpoint.

**Stan: browser DRAFT; host qualification PASS; CrowPanel firmware BUILD PASS; physical apply CLOSED.** This document distinguishes target operator contract from current v2 wire implementation. Historia i dokładne SHA są w [checkpointach](checkpoints/2026-11-07-bloomml-documentation-freeze-handoff.md).

## Target flow (2026-12-11)

[ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) is normative. One adaptive ML-primary controller: available Inside/Outside measurements, selected targets, equipment functions. Joint optimization of feasible goals, no manually wired climate processes, no mandatory full inventory. Automatic installation-specific learning and validated persistent state on ESP32. Rule fallback; independent Safety and OutputSupervisor. Offline Kaggle training. Current Rule/Shadow authority and hardware gates unchanged until qualified. A neutral compiler derives compatible routes. V2 migration preserves explicit intentions or rejects ambiguity; independently required safety routes remain. Partial inventory can be structurally valid without physical admission.

## Current implementation (legacy v2 compatibility, not target flow)

```text
Konfigurator / (DeviceProfile v2, offline JSON)
  DeviceRegistry -> SignalRegistry -> ProcessRegistry
      -> OutputRegistry -> ProcessBindings -> Board Readiness
  [DRAFT / EXPORT / PREVIEW ONLY, no device authorization]
                         |
                no live endpoint
                         X
  IpoProfileActivationTransaction (source exists, NOT callable)
    preview -> C2 neutral compilation -> unchanged board admission
      -> physical qualification -> NVS commit
      -> shared Rule/lamp RAM apply -> readback -> rollback
    Gate: ClosedIpoActivationGate, always denies
                         X
   Physical outputs are never granted by IPO v2

Current real-input firmware on boot:
  Mint RAM schedule -> Rule + lamp schedule
  TP357 / SCD41 / Xiaomi -> bounded observation registry -> graph freshness selector
  DS3231 -> configured clock -> Rule + lamp schedule
  Rule + LampSafety -> OutputSupervisor -> RF433 transport
  NVS gb_ipoprof -> read-only diagnostic stored state
  Console/e-ink -> observer (not output authority)
```

**Zapis w NVS nigdy nie jest wystarczającym dowodem aktywacji.** `stored`, `active RAM`, `requested`, `resolved`, `attempted` i `observed physical` muszą pozostawać odrębne. Samo nadanie RF433 nie potwierdza rzeczywistego przełączenia gniazda.

## Current DeviceProfile v2 compatibility

M05: opcjonalne cele CO₂ dzień/noc (400–1700 ppm, wyłączone domyślnie), profil wire v2 czyta v1 z wyłączonym CO₂. Ocena osiągalności i priorytety Rule są diagnostyką decyzji, nie gwarancją fizycznej realizacji. [Checkpoint M05](checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md).

- Schemat: `schemas/device-profile.v2.schema.json`; przykład `profiles/crowpanel-ipo.v2.json`; status eksportu `draft_not_applied`.
- `DeviceRegistry`: ID, driver, locator/adres, enabled oraz katalog możliwości, w tym role **przyszłe**, które nie są automatycznie sprzętowo obsługiwane.
- `SignalRegistry`: semantyczna rola, kanał, źródło podstawowe/zapasowe, priorytet i jednostki; odczyt invalid/stale/nonfinite jest nieużywalny. Fallback i zamiana źródeł są testowane programowo; alternatywne grafy nie są dopuszczone do fizycznej aktywacji na CrowPanel. Opcjonalne W/Wh (shelly.meter) to wyłącznie kontrakt wejściowy draft.
- M04: ConfiguredOutputEquipment wiąże 1–7 ról MVP z adapterami i wyprowadza ClimateCapabilities, konfigurację supervisora oraz polityki dwell. Szkic z zerem wyjść jest poprawny, lecz wykonanie odmawia startu. Shelly switch/meter jest tylko kontraktem draft oraz fake; fizyczna aktywacja nadal wyłącznie według istniejącego Mint i bramek. Persistence v2 odczytuje v1 i nie uznaje komendy za obserwację fizyczną. [Checkpoint M04](checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md).
- `ProcessRegistry`: temperatura, RH/VPD, harmonogram lampy, ochrona CO₂; fizyczne safety nie zależy od edytowalności grafu.
- `OutputRegistry`: rola, unikatowy fizyczny endpoint, stan safe-OFF, minimalny czas ON/OFF. `ProcessBindings` ogranicza do dozwolonych efektów.
- Symboliczny `OutputArbiter` może podglądać zgodne propozycje, lecz **nie wysyła komend**.
- Limity szkicu: 24 urządzenia, 16 źródeł/wiązań sygnałów, 24 wyjścia, 16 procesów, 48 relacji, do 4 źródeł na rolę; maksimum wejściowego JSON firmware **32 KiB**, wire binary **1536 B**. Limity modelu nie stanowią deklaracji obsługi nowych urządzeń.
- Walidator B5 wymaga obecnych driverów/adresów, SCD41 CO₂, referencyjnych RF433 endpointów, pięciu istotnych linków, ograniczeń dwell i `exhaust_fan_available=true`. Jego `applyEnabled=false` nie jest błędem UI, lecz obowiązującą blokadą.

## Fizyczny CrowPanel Mint — faktycznie zaimplementowane źródła

| Funkcja | Źródło / transport | Uwaga |
| --- | --- | --- |
| Temperatura i RH wewnątrz | TP357 BLE, urządzenie 1 | Rule i niezależny LampSafety; timeout pomiaru typowo 30 s |
| CO₂ | SCD41 I²C `0x62`, urządzenie 2 | T/RH dostępne w rejestrze wejść, ale nie są sprzętowo zakwalifikowanym fallbackiem |
| Otoczenie T/RH | Xiaomi BLE, urządzenie 3 | Informacja pomocnicza |
| Zegar | DS3231 I²C `0x68` | Dzień / noc Mint |
| Wyciąg | RF433 socket 1 | Rule + safety, min ON/OFF 120/120 s |
| Lampa | RF433 socket 2 | Harmonogram + termiczne safety |
| Nawilżacz | RF433 socket 3 | Rule + safety, min ON/OFF 180/180 s |
| Wyświetlacz | SSD1680 296×128 | Obserwator, bez praw sterowania |

Mint w RAM: dzień 06:00–22:00 **24.5°C / 58% RH / 1.2 kPa**, noc **21.5°C / 65% RH / 0.9 kPa**, tryb RH, CO₂ target off. Niezależny termiczny interlock lampy: **trip ≥28°C, recovery ≤26°C przez nieprzerwane 10 minut**. Grzałki, chłodzenie, pompy, dozownik CO₂, PWM/GPIO/Modbus itp. są wyłącznie projektowymi możliwościami grafu, a nie nowymi aktywnymi fizycznymi wyjściami.

## Podział odpowiedzialności w kodzie

| Moduł | Odpowiedzialność / limit |
| --- | --- |
| `web/src/domain/ipo-*.ts` + `/` | Offline draft, walidacja, board readiness; bez live apply |
| `lib/ipo_profile/src/IpoGraph.h` / `IpoBoardAdmission.h` | Bounded model i stała referencyjna mapa CrowPanel; nie pozwolenie na RF |
| `IpoInputReadingRegistry.h` / `RuntimeInputRegistry.h` / `IpoSignalSelector.h` | Rejestr odczytów według drivera i locatora; wybór semantycznej roli według grafu i priorytetu |
| `ConfiguredClockSource.h` | Wybór zegara i współdzielony odczyt dla harmonogramu i Rule |
| `IpoProfileJsonDecode.cpp` | Ścisły JSON → typowany graf i schedule; odrzucanie unsupported |
| `IpoProfileWire.h` / `IpoProfileNvsJournal.cpp` | CRC, wersje, dwa sloty w izolowanym `gb_ipoprof`; zapis nie oznacza zastosowania |
| `RuntimeScheduleProfileOwner` | Jeden bieżący profil RAM czytany przez Rule i harmonogram lampy |
| `IpoProfileActivationTransaction.h` | Istniejący pojedynczy owner preview/validate/commit/apply/readback/rollback; neutralny plan C2 w przygotowaniu |
| `ClosedIpoActivationGate` | Produkcyjna odmowa aktywacji; nie zastępować permissive gate bez hardware sign-off |
| `OutputSupervisor` + `LampSafety` | Wyłączna własność fizycznych wyjść i nieusuwalne termiczne safety |
| `Stage28ServiceConsole` | Odrębne statusy aktywnego Mint, NVS i przygotowanej, lecz zablokowanej aktywacji |

W przypadku nieudanego rollbacku transakcja zwraca `Quarantined` i wymaga zatrzaśniętej blokady; dopóki realna supervisor-owned bramka nie istnieje, produkcyjny gate jest zamknięty. Po restarcie nie wykonujemy auto-apply z NVS.

## Interfejsy i zgodność wsteczna

- `/` — główny szkic IPO v2 (import/eksport).
- `/lab/profile-v1` — zachowany legacy v1 i jawna migracja danych.
- `/lab/v5` — badawcze v5; `/chamber-3d` — niezależna geometria.
- Climate-v6 (44 ML features/6 outputs), starsze v4 (128/15) i v5 (228/25) nie są wymienne z DeviceProfile v2.
- Historyczny `tools/panel/` obsługuje demo/research serial JSON; **nie** jest gotową, uwierzytelnioną bramką production IPO.

## Kwalifikacja i kolejność dalszych zmian

**Zaliczone:** host C++ IPO **3/3**, B5 Vitest **9/9**, host NVS fault matrix (prawdziwy plik adaptera z mock API), safety/lifecycle **3/3**, real-input CrowPanel ESP-IDF **BUILD PASS** na `1a1b3de8`. **H0 PASS, H1 PARTIAL:** odnotowano ograniczone próby sprzętowe na CrowPanel z fake-locked outputs; fizyczny NVS/recovery pominięto. Pozostałe testy urządzeniowe (stale/invalid, termika, stabilność, potwierdzenie odbiorników, SD po włożeniu karty) są odroczone. Output lock i API pozostają niedopuszczone.

**M06 — CLOSED_SCOPED:** integracja draft → walidacja → neutralny plan wykonawczy → host/fake runtime, bez aktywacji. C1 offline subset qualification CLOSED_SCOPED; C2 neutral semantic compiler/migration CLOSED_SCOPED offline execution ([checkpoint](checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md)); published and accepted; UX paused. P1 reuses C2 in host preview with separate compiler/board status; neutral subset plans do not gain durable-wire admission. Native neutral persistence and activation are not admitted. No runtime apply. See [P1/C4 boundary](P1_BACKEND_INTEGRATION.md). **Osobny następny krok sprzętowy po decyzji operatora:** sprawdzić aktualny autoryzowany port `/dev/cu.usbserial-130` i ponownie potwierdzić izolację przed pozostałą kwalifikacją H1; H2/H3 dopiero po jej zaliczeniu. Nie powtarzać zablokowanego zadania NVS w tym trybie. Szczegółowy plan: [NEXT_CHAT.md](NEXT_CHAT.md).
