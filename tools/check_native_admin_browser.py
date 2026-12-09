"""Maintained offline native-admin browser regressions against a verified native-admin package."""

import argparse
import gzip
import hashlib
import json
import re
from pathlib import Path
from urllib.parse import urlsplit

from playwright.sync_api import expect, sync_playwright

from tools.native_admin_assets import ASSET, MAX_FILES, MAX_PACKED_BYTES, MAX_RAW_BYTES, MIME

ORIGIN = "http://bloomml.invalid"
VIEWPORTS = {"desktop": {"width": 1280, "height": 900}, "mobile": {"width": 390, "height": 844}}


def load_assets(package, expected_digest):
    manifest_bytes = (package / "manifest.json").read_bytes()
    if hashlib.sha256(manifest_bytes).hexdigest() != expected_digest:
        raise ValueError("manifest digest mismatch")
    manifest = json.loads(manifest_bytes)
    if manifest["format"] != 1 or not 1 <= len(manifest["assets"]) <= MAX_FILES:
        raise ValueError("unsupported manifest")
    assets = {}
    packed_total = raw_total = 0
    for item in manifest["assets"]:
        name = item["path"]
        if name != "native-admin.html" and not ASSET.fullmatch(name):
            raise ValueError("unexpected asset path")
        path = package / name
        route = "/" if name == "native-admin.html" else "/" + name
        if route in assets or not path.resolve().is_relative_to(package.resolve()):
            raise ValueError("duplicate or escaped asset path")
        packed = path.read_bytes()
        packed_total += len(packed)
        if (
            packed_total > MAX_PACKED_BYTES
            or len(packed) != item["packed_bytes"]
            or hashlib.sha256(packed).hexdigest() != item["sha256"]
        ):
            raise ValueError("packed asset mismatch")
        if item["content_encoding"] == "gzip":
            body = gzip.decompress(packed)
        elif item["content_encoding"] == "identity":
            body = packed
        else:
            raise ValueError("unknown content encoding")
        raw_total += len(body)
        if raw_total > MAX_RAW_BYTES or len(body) != item["raw_bytes"]:
            raise ValueError("raw asset mismatch")
        assets[route] = (body, MIME[path.suffix])
    if (
        "/" not in assets
        or packed_total != manifest["packed_bytes"]
        or raw_total != manifest["raw_bytes"]
    ):
        raise ValueError("incomplete package")
    return assets


class OfflineRoutes:
    """Intercept all requests and refuse non-allowlisted targets and methods."""

    def __init__(self, assets, responses):
        self.assets = assets
        self.responses = responses
        self.requests = []
        self.unexpected = []

    def handle(self, route):
        req = route.request
        url = urlsplit(req.url)
        if (
            url.scheme == "http"
            and url.netloc == "bloomml.invalid"
            and not url.query
            and req.method == "GET"
        ):
            if url.path in self.assets:
                body, content_type = self.assets[url.path]
                route.fulfill(status=200, body=body, content_type=content_type)
                return
            if url.path in self.responses:
                self.requests.append((req.method, url.path))
                payload = self.responses[url.path]()
                if payload is None:
                    route.abort()
                else:
                    route.fulfill(status=200, json=payload)
                return
            if url.path == "/favicon.ico":
                route.abort()
                return
        self.unexpected.append((req.method, req.url))
        route.abort()

    def verify(self, errors):
        assert not self.unexpected, self.unexpected
        assert not errors, errors


def navigate(page, label):
    button = page.get_by_role("button", name=label, exact=True)
    if page.evaluate("window.matchMedia('(max-width: 767px)').matches"):
        # Wait for the previous Sheet exit animation to finish, rather than
        # clicking its still-visible but already closing menu.
        expect(page.get_by_role("dialog")).to_have_count(0)
        page.get_by_role("button", name="Toggle Sidebar").click()
        expect(page.get_by_role("dialog")).to_be_visible()
    expect(button).to_be_visible()
    button.click()
    if not page.evaluate("window.matchMedia('(max-width: 767px)').matches"):
        expect(button).to_have_attribute("aria-pressed", "true")
    if page.evaluate("window.matchMedia('(max-width: 767px)').matches"):
        expect(page.get_by_role("dialog")).to_have_count(0)


def ipo_roundtrip(page, name):
    navigate(page, "Urządzenia")
    expect(page.get_by_text("Szkic offline · bez apply", exact=True)).to_be_visible()
    navigate(page, "Profil")
    expect(
        page.get_by_text("Profil mieści się w aktualnych możliwościach referencyjnej mapy Mint.")
    ).to_be_visible()
    profile_id = page.locator("#ipo_profile_id")
    original_id = profile_id.input_value()
    changed_id = "offline_test_" + name
    profile_id.fill(changed_id)
    navigate(page, "Cele")
    expect(profile_id).to_have_count(0)
    expect(page.locator("#ipo_day")).to_be_visible()
    navigate(page, "Profil")
    expect(profile_id).to_have_value(changed_id)
    expect(page.locator("#ipo_day")).to_have_count(0)
    navigate(page, "Urządzenia")
    field = page.locator("#tp357_label")
    original = field.input_value()
    changed = "TP357 test offline " + name
    field.fill(changed)
    navigate(page, "Dashboard")
    navigate(page, "Urządzenia")
    expect(field).to_have_value(changed)
    navigate(page, "Profil")
    with page.expect_download() as info:
        page.get_by_role("button", name="Pobierz DeviceProfile v2", exact=True).click()
    draft = json.loads(info.value.path().read_bytes())
    assert draft["schema_version"] == 2 and draft["deployment_status"] == "draft_not_applied"
    assert draft["profile_id"] == changed_id
    assert next(x for x in draft["devices"] if x["id"] == "tp357")["label"] == changed
    assert tuple(len(draft[k]) for k in ("devices", "signals", "actuators", "links")) == (
        7,
        6,
        3,
        5,
    )
    page.get_by_role("button", name="Przywróć Mint", exact=True).click()
    expect(profile_id).to_have_value(original_id)
    navigate(page, "Urządzenia")
    expect(field).to_have_value(original)
    navigate(page, "Profil")
    upload = page.locator('input[type="file"]')
    upload.set_input_files(
        {"name": "draft.json", "mimeType": "application/json", "buffer": json.dumps(draft).encode()}
    )
    expect(profile_id).to_have_value(changed_id)
    navigate(page, "Urządzenia")
    expect(field).to_have_value(changed)
    navigate(page, "Profil")
    upload.set_input_files(
        {"name": "bad.json", "mimeType": "application/json", "buffer": b"{invalid"}
    )
    expect(page.get_by_text("Import odrzucony.", exact=False)).to_be_visible()
    navigate(page, "Urządzenia")
    expect(field).to_have_value(changed)


def run_ipo(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(
            viewport=viewport, accept_downloads=True, locale="pl-PL", service_workers="block"
        )
        try:
            routes = OfflineRoutes(
                assets, {"/api/v1/status": lambda: None, "/api/v1/shelly": lambda: None}
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            ipo_roundtrip(page, name)
            routes.verify(errors)
            print("OFFLINE_IPO_DRAFT_ROUNDTRIP_PASS", name, sorted(set(routes.requests)))
        finally:
            context.close()


def synthetic_payloads():
    status = {
        "kind": "bloomml.native-status",
        "schema_version": 1,
        "generation": 1,
        "cycle": {
            "input": {
                "measurements": {
                    "air_temperature_c": {"status": "fresh", "value": 24, "age_ms": 0},
                    "relative_humidity_pct": {"status": "fresh", "value": 55, "age_ms": 0},
                    "co2_ppm": {"status": "fresh", "value": 600, "age_ms": 0},
                }
            },
            "decision": {"mode": "ml_shadow", "authoritative_ml": False, "runtime_status": "ok"},
            "io_status": "actuator_fault_latched",
        },
        "supervisor": {"mode": "boot_locked", "output_ready": False},
        "outputs": {
            "endpoints": [
                {
                    "endpoint_id": i,
                    "requested": {"level": 0, "source": "climate"},
                    "resolved": "off",
                    "attempt": None,
                    "last_successful_command": {"state": "on", "provenance": "restored"},
                    "physical_observation": None,
                }
                for i in [1, 2, 3]
            ]
        },
        "health": {"wifi": {"state": "ip_ready"}, "storage": None, "profile": None},
    }
    meters = {
        "kind": "bloomml.shelly-meters",
        "schema_version": 1,
        "channels": [
            {
                "channel": i,
                "available": True,
                "age_ms": 500,
                "output": i == 0,
                "power_w": 0,
                "voltage_v": 245,
                "current_a": 0,
                "energy_wh": 151,
                "temperature_c": 42,
            }
            for i in [0, 1]
        ],
    }
    network = {
        "schema_version": 1,
        "configured_mode": "ap_sta",
        "active_mode": "ap_sta",
        "sta_ip": "192.168.1.20",
        "ap_ip": "192.168.4.1",
        "configuration_available": True,
        "setup_access": True,
        "ap_protected": False,
        "operation": "idle",
    }
    scan = {
        "state": "ready",
        "networks": [{"ssid_hex": "546573742d57694669", "rssi": -45, "supported": True}],
    }
    status["local_clock"] = {"valid": True, "unix_time_s": 1796592996, "last_ntp_sync_unix_s": None}
    return {
        "/api/v1/status": status,
        "/api/v1/shelly": meters,
        "/api/v1/network": network,
        "/api/v1/network/scan": scan,
    }


def run_inventory(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
        try:
            payloads = synthetic_payloads()
            phase = "healthy"
            observed = set()

            def response(path):
                observed.add((phase, path))
                if phase == "offline" or (phase == "meter_failure" and path.endswith("/shelly")):
                    return None
                if phase == "malformed" and path.endswith("/status"):
                    invalid = json.loads(json.dumps(payloads[path]))
                    invalid["outputs"]["endpoints"][0]["physical_observation"] = {
                        "state": "on",
                        "independent": "false",
                    }
                    return invalid
                return payloads[path]

            routes = OfflineRoutes(
                assets,
                {
                    path: lambda path=path: response(path)
                    for path in ("/api/v1/status", "/api/v1/shelly")
                },
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            navigate(page, "Sockets")

            def card(title):
                return page.locator('[data-slot="card"]:visible').filter(
                    has=page.locator('[data-slot="card-title"]').get_by_text(title, exact=True)
                )

            def row(title, label):
                return card(title).get_by_text(label, exact=True).locator("..").locator("dd")

            def available():
                for i in [1, 2]:
                    expect(row(f"Shelly {i}", "Moc")).to_have_text("0 W", timeout=12000)
                    expect(row(f"Shelly {i}", "Przekaźnik")).to_have_text("ON" if i == 1 else "OFF")
                    expect(row(f"Shelly {i}", "Napięcie")).to_have_text("245 V")
                for i in [1, 2, 3]:
                    expect(row(f"Wyjście {i}", "Odczyt fizyczny")).to_have_text("Niedostępne")
                    expect(row(f"Wyjście {i}", "Ostatnia komenda")).to_have_text("ON · odtworzona")
                expect(page.get_by_role("button", name="Refresh RF permission")).to_be_enabled()

            available()
            phase = "meter_failure"
            expect(row("Shelly 1", "Moc")).to_have_text("Niedostępne", timeout=12000)
            expect(row("Shelly 2", "Przekaźnik")).to_have_text("Niedostępne")
            expect(row("Wyjście 1", "Rozstrzygnięcie")).to_have_text("OFF")
            phase = "offline"
            expect(page.get_by_role("button", name="Refresh RF permission")).to_be_disabled(
                timeout=12000
            )
            expect(card("Wyjścia")).to_be_visible()
            expect(card("Wyjście 1")).to_have_count(0)
            for i in [1, 2]:
                expect(row(f"Shelly {i}", "Moc")).to_have_text("Niedostępne")
            phase = "recovered"
            available()
            phase = "malformed"
            expect(page.get_by_role("button", name="Refresh RF permission")).to_be_disabled(
                timeout=12000
            )
            expect(card("Wyjście 1")).to_have_count(0)
            for i in [1, 2]:
                expect(row(f"Shelly {i}", "Moc")).to_have_text("Niedostępne")
            phase = "recovered"
            available()
            assert ("malformed", "/api/v1/status") in observed
            assert {
                ("meter_failure", "/api/v1/shelly"),
                ("offline", "/api/v1/status"),
                ("recovered", "/api/v1/status"),
                ("recovered", "/api/v1/shelly"),
            } <= observed, observed
            routes.verify(errors)
            print("OFFLINE_INVENTORY_PASS", name, sorted(observed), flush=True)
        finally:
            context.close()


LAYOUT_MEASURE = """() => {
    const root = document.documentElement;
    const visible = e => e.getClientRects().length > 0 &&
        getComputedStyle(e).visibility !== 'hidden';
    const clip = [];
    for (const e of document.querySelectorAll(
        'button,input,select,[role=combobox],dt,dd,[data-slot=card-title]'
    )) {
        if (!visible(e)) continue;
        const r = e.getBoundingClientRect();
        if (r.width < 1) continue;
        const c = e.closest('[data-slot=card]')?.getBoundingClientRect();
        if (r.left < -2 || r.right > root.clientWidth + 2 ||
            (c && (r.left < c.left - 2 || r.right > c.right + 2))) {
            clip.push({tag:e.tagName,text:(e.getAttribute('aria-label') ||
                e.textContent || e.id || '').trim().slice(0,100),
                left:Math.round(r.left),right:Math.round(r.right),
                cardRight:c ? Math.round(c.right) : null});
        }
    }
    return {clientWidth:root.clientWidth,scrollWidth:root.scrollWidth,
        clip:clip.slice(0,20),clippedCount:clip.length};
}"""


def run_dashboard(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
        try:
            payloads = synthetic_payloads()
            decision = payloads["/api/v1/status"]["cycle"]["decision"]
            decision["rule_safe"] = {"exhaust_fan": 0.25}
            decision["ml_safe"] = {"exhaust_fan": 0.5}
            phase = "healthy"

            def response(path):
                return None if phase == "offline" else payloads[path]

            routes = OfflineRoutes(
                assets, {path: lambda path=path: response(path) for path in payloads}
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            expect(page.get_by_text("24 °C", exact=True)).to_be_visible(timeout=12000)
            expect(page.get_by_text("Stan zabezpieczeń", exact=True)).to_be_visible()
            expect(
                page.get_by_text("boot_locked · actuator_fault_latched", exact=True)
            ).to_be_visible()
            expect(page.get_by_text("ML Shadow", exact=True)).to_be_visible()
            detail = page.get_by_text("Wyciąg (Rule / Shadow)", exact=True)
            expect(detail).to_be_hidden()
            summary = page.get_by_text("Porównanie Rule / Shadow", exact=True)
            expect(summary).to_be_visible()
            summary.focus()
            page.keyboard.press("Enter")
            expect(detail).to_be_visible()
            expect(detail.locator("..").locator("dd")).to_have_text("25% / 50%")
            summary.focus()
            page.keyboard.press("Enter")
            expect(detail).to_be_hidden()
            expect(page.get_by_text("Stan zabezpieczeń", exact=True)).to_be_visible()
            rtc = page.get_by_text("Zegar RTC", exact=True).and_(page.locator(":visible"))
            expect(rtc).to_have_count(0)
            navigate(page, "Diagnostyka")
            expect(page.get_by_role("heading", name="Diagnostyka", exact=True)).to_be_visible()
            expect(rtc).to_be_visible()
            expect(
                page.get_by_text("Adres IP uzyskany", exact=True).and_(page.locator(":visible"))
            ).to_be_visible(timeout=12000)
            phase = "offline"
            expect(
                page.get_by_text("Adres IP uzyskany", exact=True).and_(page.locator(":visible"))
            ).to_have_count(0, timeout=12000)
            expect(
                page.get_by_text("Wi-Fi", exact=True)
                .and_(page.locator(":visible"))
                .locator("..")
                .locator("dd")
            ).to_have_text("Niedostępne")
            phase = "healthy"
            expect(
                page.get_by_text("Adres IP uzyskany", exact=True).and_(page.locator(":visible"))
            ).to_be_visible(timeout=12000)
            navigate(page, "Dashboard")
            expect(rtc).to_have_count(0)
            expect(page.get_by_text("Stan zabezpieczeń", exact=True)).to_be_visible()
            routes.verify(errors)
            print("OFFLINE_DASHBOARD_HIERARCHY_PASS", name, flush=True)
            print("OFFLINE_DIAGNOSTICS_RECOVERY_PASS", name, flush=True)
        finally:
            context.close()


def run_layout(browser, assets):
    cases = 0
    issues = []
    for viewport in VIEWPORTS.values():
        for theme in ("light", "dark"):
            context = browser.new_context(
                viewport=viewport, locale="pl-PL", color_scheme=theme, service_workers="block"
            )
            try:
                payloads = synthetic_payloads()
                routes = OfflineRoutes(
                    assets, {path: lambda path=path: payloads[path] for path in payloads}
                )
                context.route("**/*", routes.handle)
                page = context.new_page()
                errors = []
                page.on("pageerror", lambda error: errors.append(str(error)))
                page.goto(ORIGIN + "/", wait_until="domcontentloaded")
                for _ in range(3):
                    if page.locator("html").evaluate("(e,t)=>e.classList.contains(t)", theme):
                        break
                    page.get_by_role("button", name="Change theme").click()
                expect(page.locator("html")).to_have_class(re.compile(r"\b" + theme + r"\b"))
                trigger = page.get_by_role("button", name="Toggle Sidebar")
                if viewport["width"] < 768:
                    trigger.click()
                    dialog = page.get_by_role("dialog")
                    expect(dialog).to_be_visible()
                    menu_button = dialog.get_by_role("button", name="Dashboard", exact=True)
                    menu_button.focus()
                    expect(menu_button).to_be_focused()
                    page.keyboard.press("Escape")
                    expect(dialog).to_have_count(0)
                    print("MOBILE_MENU_ESCAPE_PASS", theme, flush=True)
                    expect(trigger).to_be_focused()
                    print("MOBILE_MENU_FOCUS_RETURN_PASS", theme, flush=True)
                    navigate(page, "Diagnostyka")
                    expect(trigger).to_be_focused()
                    print("MOBILE_MENU_NAVIGATION_FOCUS_RETURN_PASS", theme, flush=True)
                else:
                    trigger.click()
                    expect(
                        page.get_by_role("button", name="Diagnostyka", exact=True)
                    ).to_be_visible()
                    trigger.click()
                for tab, marker in [
                    ("Dashboard", "Stan zabezpieczeń"),
                    ("Diagnostyka", "Zegar RTC"),
                    ("Sockets", "Manual RF control (lab)"),
                    ("Urządzenia", "Szkic offline · bez apply"),
                    ("Sygnały", "Szkic offline · bez apply"),
                    ("Wyjścia", "Szkic offline · bez apply"),
                    ("Procesy", "Szkic offline · bez apply"),
                    ("Cele", "Szkic offline · bez apply"),
                    ("Profil", "Szkic offline · bez apply"),
                    ("Network", "Wi-Fi status"),
                ]:
                    navigate(page, tab)
                    expect(
                        page.get_by_text(marker, exact=True).and_(page.locator(":visible"))
                    ).to_be_visible(timeout=12000)
                    if tab in ("Urządzenia", "Sygnały", "Wyjścia", "Procesy", "Cele", "Profil"):
                        expect(page.get_by_role("heading", name=tab, exact=True)).to_be_visible()
                        expect(page.get_by_role("tablist")).to_have_count(0)
                        expect(
                            page.locator('[data-slot="card-title"]')
                            .filter(has_text=re.compile("^" + tab + "$"))
                            .and_(page.locator(":visible"))
                        ).to_have_count(0)
                    if tab == "Sockets":
                        expect(
                            page.get_by_text("Shelly 1", exact=True).and_(page.locator(":visible"))
                        ).to_be_visible(timeout=12000)
                    if tab == "Network":
                        expect(page.get_by_text("192.168.1.20", exact=True)).to_be_visible(
                            timeout=12000
                        )
                    page.evaluate("document.fonts.ready")
                    measured = page.evaluate(LAYOUT_MEASURE)
                    cases += 1
                    print("LAYOUT_AUDIT", viewport["width"], theme, tab, measured, flush=True)
                    if (
                        measured["scrollWidth"] > measured["clientWidth"] + 2
                        or measured["clippedCount"]
                    ):
                        issues.append((viewport["width"], theme, tab, measured))
                routes.verify(errors)
            finally:
                context.close()
    assert cases == 40, cases
    assert not issues, issues
    print("LAYOUT_AUDIT_PASS", cases, flush=True)


def run_network(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
        try:
            payloads = synthetic_payloads()
            phase = "healthy"
            observed = set()

            def response(path):
                observed.add((phase, path))
                if phase == "offline" and path.endswith("/network"):
                    return None
                if phase == "recovered" and path.endswith("/scan"):
                    return {"state": "ready", "networks": []}
                if phase == "read_only" and path.endswith("/network"):
                    return {
                        **payloads[path],
                        "setup_access": False,
                        "configuration_available": False,
                    }
                return payloads[path]

            routes = OfflineRoutes(
                assets, {path: lambda path=path: response(path) for path in payloads}
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            navigate(page, "Network")
            save = page.get_by_role("button", name="Save & Connect", exact=True)
            expect(save).to_be_enabled(timeout=12000)
            expect(
                page.get_by_text("Select a compatible network or enter SSID manually.", exact=True)
            ).to_be_visible(timeout=12000)
            page.locator("#wifi-network").click()
            page.get_by_role("option", name="Test-WiFi · -45 dBm").click()
            expect(page.locator("#wifi-network")).to_contain_text("Test-WiFi")
            phase = "offline"
            expect(save).to_be_disabled(timeout=12000)
            assert page.get_by_text("Scan or enter SSID manually.", exact=True).is_visible(), (
                "NETWORK_SCAN_STALE: old scan remained visible after status disconnect"
            )
            phase = "recovered"
            expect(
                page.get_by_text("Select a compatible network or enter SSID manually.", exact=True)
            ).to_be_visible(timeout=12000)
            expect(save).to_be_disabled()
            expect(page.locator("#wifi-network")).to_contain_text(
                "Previously selected network unavailable"
            )
            expect(
                page.get_by_text(
                    "Selected network is no longer available. Scan again or enter SSID manually.",
                    exact=True,
                )
            ).to_be_visible()
            page.locator("#wifi-network").click()
            expect(page.get_by_role("option", name="Test-WiFi · -45 dBm")).to_have_count(0)
            page.get_by_role("option", name="Enter SSID manually", exact=True).click()
            expect(page.locator("#wifi-ssid")).to_be_visible()
            expect(save).to_be_enabled()
            assert not page.get_by_text(
                "Selected network is no longer available.", exact=False
            ).is_visible()
            phase = "read_only"
            expect(
                page.get_by_text(
                    "Network changes are available only from the device AP.", exact=True
                )
            ).to_be_visible(timeout=12000)
            expect(
                page.get_by_text("Join the BloomML AP to change its password.", exact=True)
            ).to_be_visible()
            expect(page.locator("#wifi-mode")).to_have_count(0)
            expect(page.locator("#ap-password")).to_have_count(0)
            expect(save).to_have_count(0)
            phase = "offline"
            expect(page.get_by_role("button", name="Refresh", exact=True)).to_be_visible()
            expect(page.get_by_text("Unavailable", exact=True).first).to_be_visible(timeout=12000)
            expect(page.locator("#wifi-mode")).to_have_count(0)
            expect(page.locator("#ap-password")).to_have_count(0)
            phase = "healthy"
            expect(save).to_be_enabled(timeout=12000)
            expect(page.locator("#ap-password")).to_be_enabled()
            phase = "offline"
            expect(save).to_be_disabled(timeout=12000)
            expect(page.locator("#ap-password")).to_be_disabled()
            phase = "healthy"
            expect(save).to_be_enabled(timeout=12000)
            assert ("read_only", "/api/v1/network") in observed
            assert ("offline", "/api/v1/network") in observed
            assert ("recovered", "/api/v1/network/scan") in observed
            print("OFFLINE_NETWORK_READ_ONLY_RECOVERY_PASS", name, flush=True)
            routes.verify(errors)
            print("OFFLINE_NETWORK_SCAN_RECOVERY_PASS", name, sorted(observed), flush=True)
        finally:
            context.close()


def run_dialog(browser, assets):
    """Confirm and cancel a dependent device deletion without a native dialog."""
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
        try:
            routes = OfflineRoutes(
                assets, {"/api/v1/status": lambda: None, "/api/v1/shelly": lambda: None}
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            native_dialogs = []
            page.on("pageerror", lambda error: errors.append(str(error)))

            def reject_native(dialog):
                native_dialogs.append(dialog.message)
                dialog.dismiss()

            page.on("dialog", reject_native)
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            navigate(page, "Urządzenia")
            field = page.locator("#tp357_label")
            expect(field).to_be_visible()
            remove = (
                page.locator("div")
                .filter(has=field)
                .filter(has=page.get_by_role("button", name="Usuń", exact=True))
                .last.get_by_role("button", name="Usuń", exact=True)
            )
            dialog = page.get_by_role("alertdialog")
            remove.click()
            expect(dialog).to_be_visible()
            dialog.get_by_role("button", name="Anuluj", exact=True).click()
            expect(dialog).to_have_count(0)
            expect(field).to_be_visible()
            expect(remove).to_be_focused()
            remove.click()
            expect(dialog).to_be_visible()
            page.keyboard.press("Escape")
            expect(dialog).to_have_count(0)
            expect(field).to_be_visible()
            remove.click()
            dialog.get_by_role("button", name="Usuń urządzenie", exact=True).click()
            expect(dialog).to_have_count(0)
            expect(field).to_have_count(0)
            expect(
                page.get_by_role("status").filter(
                    has_text="Usunięto urządzenie i zależne powiązania wyłącznie ze szkicu."
                )
            ).to_be_visible()
            assert not native_dialogs, native_dialogs
            routes.verify(errors)
            print("OFFLINE_IPO_ALERT_DIALOG_PASS", name, flush=True)
        finally:
            context.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument(
        "--source-sha", required=True, help="Caller-supplied bundle source provenance"
    )
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument(
        "--scenario",
        action="append",
        choices=("ipo", "inventory", "layout", "network", "dialog", "dashboard"),
        help="Repeat to select focused scenarios; default runs all.",
    )
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_sha):
        parser.error("--source-sha must be a full Git SHA")
    if not re.fullmatch(r"[0-9a-f]{64}", args.manifest_sha256):
        parser.error("--manifest-sha256 must be a full SHA256")
    assets = load_assets(args.package, args.manifest_sha256)
    print("BUNDLE_SOURCE_DECLARED", args.source_sha, "MANIFEST_VERIFIED", args.manifest_sha256)
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chrome", headless=True)
        try:
            scenarios = {
                "ipo": run_ipo,
                "inventory": run_inventory,
                "layout": run_layout,
                "dashboard": run_dashboard,
                "network": run_network,
                "dialog": run_dialog,
            }
            for name in dict.fromkeys(args.scenario or scenarios):
                scenarios[name](browser, assets)
        finally:
            browser.close()
    print("NATIVE_ADMIN_OFFLINE_REGRESSION_PASS_NO_DEVICE_CONTACT_NO_ACTIVATION")


if __name__ == "__main__":
    main()
