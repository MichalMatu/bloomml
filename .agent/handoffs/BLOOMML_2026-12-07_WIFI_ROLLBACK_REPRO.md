# BloomML — Wi-Fi rollback regression design, 2026-12-07
Source pinned to 6991ae830380dc0f02f49b1ac17d3f39107f894c. Hourly SNTP monitor remains active; no main or active worktree changes, no device access.

## Executed independent reproduction
A standalone C++17 harness built with c++ -std=c++17 -Wall -Wextra -Werror -pedantic in the ChatGPT sandbox. It copied the actual two method bodies RuntimeWifiStation::applyLocal and retryLocalSta verbatim from current main, replacing the surrounding class and ESP SDK with scripted doubles. Profile credentials are symbolic test strings. This is a reduced reproduction, NOT the production owner compiled or an ESP-IDF fault injection.

Output:
```
RED R1: discarded failed rollback + regular retry requests unsaved candidate credentials
GREEN DESIGN: explicit reapplication reinstalls saved credentials
RED R2: AP-only rollback failure leaves actual driver APSTA
GREEN DESIGN: explicit AP-only restore retries mode change
```

R1 sequence: initial saved APSTA profile; apply candidate enters APSTA, configures candidate and connect fails; rollback enters AP then APSTA, saved configure fails leaving candidate config; current owner ignores false; current retryLocalSta only changes mode and requests connect, which uses candidate config. In the proposed sequence, explicitly reapplying saved profile installs saved credentials before another connect.
R2 sequence: saved AP-only; candidate applied but connect fails; driver fails subsequent set_mode(AP) during restore; owner reports failed and AP branch only stops network clock, with no retry. Proposed explicit restore retries AP mode.
These are potential behaviors under scripted driver faults, not observed real hardware failures. Same SSID with changed credentials is also an important negative case because matchesLocalStation compares SSID and IP, not the password. Reinstall saved configuration rather than trusting matching SSID when restoration is unresolved.

## Next implementation / tests
- Preserve existing Wi-Fi owner, NVS record, HTTP contract and AP admission. No direct NVS access, credentials logging, output permission or security policy change.
- Add a narrowly scoped owner-local recovery state for failed applyLocal(saved). While unresolved, prioritize bounded retry of saved profile (including AP-only), suppress regular STA retry and new SNTP observation; do not mark a failed candidate saved. Do not equate synchronous connect request success with actual association/IP confirmation. Validate generation and profile as already required. Preserve the existing ability of AP owner to submit a new valid configuration; avoid an indefinite locked UI on permanently failing hardware. Consider retry gating with an explicitly documented recovery state, not a second manager.
- Prefer regression using actual production station/owner paths with test doubles or a small portable state helper actually consumed by the owner. Cases: candidate apply failure, candidate timeout, NVS save failure + restore failure, repeated restore failure with bounded rate, eventual restore success, AP-only rollback failure, same SSID/different credentials, no SNTP while restoration unresolved, successful candidate clears recovery, normal reconnect unchanged. Do not add a real fault injection or reflash during active hour observation.
- Existing host CMakeLists has WiFi readiness, clock sample, NVS and provisioning codec tests, but no direct runLocal SDK lifecycle test identified. Check test seam in actual worktree before refactor; use focused host tests and real target compile after hourly observation. Do not claim GREEN production based on sandbox harness.
- Separate SNTP hourly observation and real STA reconnect remain independent. H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED; preserve historical tool blockers.
