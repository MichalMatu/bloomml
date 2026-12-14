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
            if url.path == "/api/v1/release":
                match = re.search(
                    rb'<meta name="bloomml-frontend-source" content="([0-9a-f]{64})"',
                    self.assets["/"][0],
                )
                if match is None:
                    route.abort()
                else:
                    route.fulfill(
                        status=200,
                        json={
                            "firmware_git_sha": "a" * 40,
                            "frontend_source_sha256": match[1].decode(),
                            "package_sha256": "c" * 64,
                        },
                    )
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
    button = page.get_by_role(
        "button", name="BloomML" if label == "Dashboard" else label, exact=True
    )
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


def add_sensor(page, selector, name):
    page.get_by_role("button", name="Add sensor", exact=True).click()
    sheet = page.get_by_role("dialog")
    expect(sheet).to_be_visible()
    sheet.get_by_role("combobox", name=selector, exact=True).click()
    page.get_by_role("option", name=name, exact=False).click()
    sheet.get_by_role("button", name="Add sensor", exact=True).click()
    expect(sheet).to_have_count(0)


def ipo_roundtrip(page, name):
    navigate(page, "Input")
    expect(page.get_by_text("No sensors added.", exact=True)).to_be_visible()
    expect(page.get_by_text("Detected sensors", exact=True)).to_have_count(0)
    expect(page.get_by_role("button", name="Add TP357-4455", exact=True)).to_have_count(0)
    add_sensor(page, "Discovered sensors", "TP357-4455")
    add_sensor(page, "Onboard sensors", "SCD41")
    changed = "Inside test " + name
    page.get_by_role("button", name="Edit TP357-4455").click()
    sheet = page.get_by_role("dialog")
    sheet.get_by_label("Name", exact=True).fill(changed)
    sheet.get_by_role("button", name="Save", exact=True).click()
    expect(sheet).to_have_count(0)
    role = page.get_by_role("combobox", name="Role for " + changed, exact=True)
    role.click()
    page.get_by_role("option", name="Inside", exact=True).click()
    expect(role).to_contain_text("Inside")
    page.get_by_role("button", name="Edit " + changed, exact=True).click()
    sheet = page.get_by_role("dialog")
    sheet.get_by_role("switch", name="Enabled").click()
    sheet.get_by_role("button", name="Save", exact=True).click()
    expect(role).to_be_disabled()
    page.get_by_role("button", name="Edit " + changed, exact=True).click()
    sheet.get_by_role("switch", name="Enabled").click()
    sheet.get_by_role("button", name="Save", exact=True).click()
    expect(role).to_be_enabled()

    navigate(page, "Output")
    expect(page.get_by_text("No outputs configured.", exact=True)).to_be_visible()
    page.get_by_role("button", name="Add output", exact=True).click()
    sheet.get_by_role("textbox", name="Name", exact=True).fill("Spare fan")
    expect(sheet.get_by_role("combobox", name="RF433 profile")).to_contain_text("Socket 1")
    expect(sheet.get_by_label("ON code", exact=True)).to_have_value("906118656")
    expect(sheet.get_by_label("OFF code", exact=True)).to_have_value("1040336384")
    sheet.get_by_role("button", name="Add output", exact=True).click()
    expect(sheet).to_have_count(0)
    expect(page.get_by_role("button", name="Edit Spare fan")).to_be_visible()
    navigate(page, "Processing")
    expect(page.get_by_role("button", name="Add process")).to_have_count(0)
    expect(page.get_by_role("button", name="Edit Temperature control")).to_have_count(0)
    navigate(page, "Dashboard")
    page.get_by_role("button", name="Edit Temperature", exact=True).click()
    expect(sheet.locator("#ipo_t_day")).to_be_visible()
    expect(sheet.locator("#ipo_h_day")).to_have_count(0)
    sheet.locator("#ipo_t_day").fill("25")
    sheet.get_by_role("button", name="Save targets", exact=True).click()
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    expect(page.get_by_text("Day · 25°C", exact=True)).to_be_visible()
    page.get_by_role("button", name="Edit Humidity", exact=True).click()
    expect(sheet.locator("#ipo_h_day")).to_be_visible()
    expect(sheet.locator("#ipo_t_day")).to_have_count(0)
    sheet.locator("#ipo_h_day").fill("60")
    sheet.get_by_role("button", name="Save targets", exact=True).click()
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    expect(page.get_by_text("Day · 60% RH", exact=True)).to_be_visible()
    expect(page.get_by_role("button", name="Dashboard", exact=True)).to_have_count(0)
    page.get_by_role("button", name="Edit CO₂ target", exact=True).click()
    expect(sheet.locator("#ipo_co2_day")).to_have_value("")
    expect(sheet.locator("#ipo_co2_night")).to_have_value("")
    expect(sheet.locator("#ipo_co2_enabled_day")).to_have_count(0)
    day = sheet.locator("#ipo_co2_day")
    day.fill("850")
    sheet.get_by_role("button", name="Save targets", exact=True).click()
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    page.get_by_role("button", name="Edit CO₂", exact=True).click()
    expect(sheet.locator("#ipo_co2_day")).to_have_value("850")
    sheet.locator("#ipo_co2_day").fill("")
    sheet.get_by_role("button", name="Save targets", exact=True).click()
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    page.get_by_role("button", name="Edit Day / night", exact=True).click()
    expect(sheet.locator("#ipo_day")).to_be_visible()
    expect(sheet.locator("#ipo_t_day")).to_have_count(0)
    sheet.locator("#ipo_day").fill("")
    expect(sheet.get_by_role("button", name="Save targets", exact=True)).to_be_disabled()
    sheet.locator("#ipo_day").fill("7")
    sheet.get_by_role("button", name="Save targets", exact=True).click()
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    page.get_by_role("button", name="Edit Temperature", exact=True).click()
    expect(sheet.locator("#ipo_t_day")).to_have_value("25")
    expect(sheet.locator("#ipo_t_night")).to_have_value("21.5")
    page.keyboard.press("Escape")
    expect(sheet).to_have_count(0)
    navigate(page, "Input")
    expect(role).to_contain_text("Inside")
    navigate(page, "Settings")
    profile_id = page.locator("#ipo_profile_id")
    original_id = profile_id.input_value()
    changed_id = "offline_test_" + name
    profile_id.fill(changed_id)
    expect(page.get_by_text("Saved in this browser", exact=True)).to_be_visible()
    with page.expect_download() as info:
        page.get_by_role("button", name="Export", exact=True).click()
    draft = json.loads(info.value.path().read_bytes())
    assert draft["schema_version"] == 2 and draft["deployment_status"] == "draft_not_applied"
    assert draft["profile_id"] == changed_id
    sensor = next(x for x in draft["devices"] if x["label"] == changed)
    assert sensor["locator"] == "ble:00:11:22:33:44:55" and sensor["enabled"]
    assert all(
        any(
            src["device_id"] == sensor["id"]
            for src in next(s for s in draft["signals"] if s["role"] == role)["sources"]
        )
        for role in ("inside.temperature_c", "inside.humidity_pct")
    )
    assert any(d["locator"] == "socket:1" and d["label"] == "Spare fan" for d in draft["devices"])
    assert len(draft["actuators"]) == 1
    assert {
        next(p["kind"] for p in draft["processes"] if p["id"] == link["process_id"])
        for link in draft["links"]
        if link["effect"] == "ventilate"
    } == {"temperature", "humidity", "co2_safety"}
    assert all(link["actuator_id"] == draft["actuators"][0]["id"] for link in draft["links"])
    assert len(draft["links"]) == 3
    assert draft["control"]["targets"]["day"]["air_temperature_c"] == 25
    assert draft["control"]["targets"]["day"]["relative_humidity_pct"] == 60
    assert draft["control"]["schedule"]["day_start_hour"] == 7
    page.reload(wait_until="domcontentloaded")
    navigate(page, "Settings")
    expect(profile_id).to_have_value(changed_id)
    navigate(page, "Input")
    expect(page.get_by_role("button", name="Edit " + changed, exact=True)).to_be_visible()
    navigate(page, "Settings")
    page.get_by_role("button", name="Reset draft", exact=True).click()
    expect(profile_id).to_have_value(original_id)
    navigate(page, "Input")
    expect(page.get_by_text("No sensors added.", exact=True)).to_be_visible()
    navigate(page, "Settings")
    upload = page.locator('input[type="file"]')
    upload.set_input_files(
        {"name": "draft.json", "mimeType": "application/json", "buffer": json.dumps(draft).encode()}
    )
    expect(profile_id).to_have_value(changed_id)
    upload.set_input_files(
        {"name": "bad.json", "mimeType": "application/json", "buffer": b"{invalid"}
    )
    expect(page.get_by_text("Import rejected.", exact=False)).to_be_visible()
    navigate(page, "Input")
    expect(page.get_by_role("button", name="Edit " + changed, exact=True)).to_be_visible()


def run_ipo(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(
            viewport=viewport, accept_downloads=True, locale="pl-PL", service_workers="block"
        )
        try:
            routes = OfflineRoutes(
                assets,
                {
                    "/api/v1/status": lambda: None,
                    "/api/v1/shelly": lambda: None,
                    "/api/v1/ble/discovery": lambda: synthetic_payloads()["/api/v1/ble/discovery"],
                },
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
        "/api/v1/ble/discovery": {
            "schema_version": 1,
            "devices": [
                {
                    "mac": "00:11:22:33:44:55",
                    "kind": "tp357",
                    "accepted": 1,
                    "last_valid_age_ms": 1000,
                    "temperature_c": 24,
                    "humidity_pct": 55,
                    "reported_battery_pct": 100,
                    "rssi_dbm": -42,
                }
            ],
        },
        "/api/v1/network": network,
        "/api/v1/network/scan": scan,
    }


def run_owner_outputs(browser, assets):
    # Exercise only newly introduced typed addresses and explicit readback
    # association. No request in this scenario can reach a physical device.
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
        try:
            payloads = synthetic_payloads()
            phase = "fresh"
            requested = []
            locator = "shelly:192.168.1.20:0"
            routes = OfflineRoutes(
                assets, {path: lambda path=path: payloads[path] for path in payloads}
            )

            def handle(route):
                req = route.request
                if req.url == ORIGIN + "/api/v1/shelly" and req.method == "GET":
                    lookup = req.headers.get("x-bloomml-shelly-locators", "")
                    requested.append(lookup)
                    frame = json.loads(json.dumps(payloads["/api/v1/shelly"]))
                    if locator in lookup.split(",") and phase == "fresh":
                        frame["channels"][0]["locator"] = locator
                    if phase == "offline":
                        route.abort()
                    else:
                        route.fulfill(status=200, json=frame)
                    return
                routes.handle(route)

            context.route("**/*", handle)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            navigate(page, "Output")

            def add():
                page.get_by_role("button", name="Add output", exact=True).click()
                sheet = page.get_by_role("dialog")
                expect(sheet).to_be_visible()
                return sheet

            sheet = add()
            sheet.get_by_role("combobox", name="RF433 profile").click()
            page.get_by_role("option", name="Custom", exact=True).click()
            sheet.get_by_role("textbox", name="Name", exact=True).fill("Custom socket")
            sheet.get_by_label("ON code", exact=True).fill("12345")
            expect(sheet.get_by_role("button", name="Add output", exact=True)).to_be_disabled()
            sheet.get_by_label("OFF code", exact=True).fill("54321")
            sheet.get_by_label("Bit length", exact=True).fill("16")
            sheet.get_by_role("button", name="Add output", exact=True).click()
            expect(sheet).to_have_count(0)
            page.get_by_role("button", name="Edit Custom socket", exact=True).click()
            expect(sheet.get_by_label("ON code", exact=True)).to_have_value("12345")
            expect(sheet.get_by_label("OFF code", exact=True)).to_have_value("54321")
            expect(sheet.get_by_label("Bit length", exact=True)).to_have_value("16")
            page.keyboard.press("Escape")
            expect(sheet).to_have_count(0)
            sheet = add()
            sheet.get_by_role("combobox", name="Device type").click()
            expect(
                page.get_by_role("option", name="Shelly — relay and metering", exact=True)
            ).to_be_visible()
            expect(
                page.get_by_role("option", name=re.compile("GPIO relay.*planned"))
            ).to_be_visible()
            page.get_by_role("option", name="Shelly — relay and metering", exact=True).click()
            sheet.get_by_role("textbox", name="Name", exact=True).fill("Bound meter")
            sheet.get_by_label("IP address", exact=True).fill("8.8.8.8")
            expect(sheet.get_by_role("button", name="Add output", exact=True)).to_be_disabled()
            sheet.get_by_label("IP address", exact=True).fill("192.168.1.20")
            sheet.get_by_role("button", name="Add output", exact=True).click()
            expect(sheet).to_have_count(0)
            card = page.get_by_role("button", name="Edit Bound meter", exact=True).locator(
                'xpath=ancestor::*[@data-slot="card"][1]'
            )
            expect(card.get_by_text("245 V", exact=True)).to_be_visible(timeout=12000)
            expect(card.get_by_text("0 W", exact=True)).to_be_visible()
            assert any(locator in entry.split(",") for entry in requested)
            phase = "unbound"
            expect(card.get_by_text("245 V", exact=True)).to_have_count(0, timeout=12000)
            expect(card.get_by_text("No verified meter reading", exact=True)).to_be_visible()
            phase = "fresh"
            expect(card.get_by_text("245 V", exact=True)).to_be_visible(timeout=12000)
            phase = "offline"
            expect(card.get_by_text("245 V", exact=True)).to_have_count(0, timeout=12000)
            routes.verify(errors)
            print("OFFLINE_OWNER_OUTPUT_ADDRESS_AND_READBACK_PASS", name, flush=True)
        finally:
            context.close()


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
            navigate(page, "Output")
            expect(page.get_by_text("No outputs configured.", exact=True)).to_be_visible()
            expect(page.get_by_text("Live observations", exact=True)).to_have_count(0)
            expect(page.get_by_role("button", name="Refresh RF permission")).to_have_count(0)
            navigate(page, "Diagnostics")
            page.get_by_text("Output diagnostics and RF service", exact=True).click()

            def card(title):
                return (
                    page.locator('[data-slot="card-title"]:visible')
                    .get_by_text(title, exact=True)
                    .locator('xpath=ancestor::*[@data-slot="card"][1]')
                )

            def row(title, label):
                return card(title).get_by_text(label, exact=True).locator("..").locator("dd")

            def available():
                for i in [1, 2]:
                    expect(row(f"Shelly {i}", "Power")).to_have_text("0 W", timeout=12000)
                    expect(row(f"Shelly {i}", "Relay")).to_have_text("ON" if i == 1 else "OFF")
                    expect(row(f"Shelly {i}", "Voltage")).to_have_text("245 V")
                for i in [1, 2, 3]:
                    expect(row(f"Output {i}", "Physical readback")).to_have_text("Unavailable")
                    expect(row(f"Output {i}", "Last command")).to_have_text("ON · restored")
                expect(page.get_by_role("button", name="Refresh RF permission")).to_be_enabled()

            available()
            phase = "meter_failure"
            expect(row("Shelly 1", "Power")).to_have_text("Unavailable", timeout=12000)
            expect(row("Shelly 2", "Relay")).to_have_text("Unavailable")
            expect(row("Output 1", "Resolution")).to_have_text("OFF")
            phase = "offline"
            expect(page.get_by_role("button", name="Refresh RF permission")).to_be_disabled(
                timeout=12000
            )
            expect(card("Outputs")).to_be_visible()
            expect(card("Output 1")).to_have_count(0)
            for i in [1, 2]:
                expect(row(f"Shelly {i}", "Power")).to_have_text("Unavailable")
            phase = "recovered"
            available()
            phase = "malformed"
            expect(page.get_by_role("button", name="Refresh RF permission")).to_be_disabled(
                timeout=12000
            )
            expect(card("Output 1")).to_have_count(0)
            for i in [1, 2]:
                expect(row(f"Shelly {i}", "Power")).to_have_text("Unavailable")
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
            decision["rule_goals"] = {
                "unmet": 1,
                "measurement_unusable": 0,
                "target_invalid": 0,
                "no_equipment": 1,
                "no_usable_route": 0,
                "constrained": 0,
                "conditional_ventilation": 0,
                "disabled": 4,
                "ventilation_uncertain": 0,
            }
            decision["safety_interventions"] = 1 << 8
            current = payloads["/api/v1/status"]["cycle"]["input"]
            current["humidity_mode"] = "rh"
            current["targets"] = {
                "air_temperature_c": 25,
                "relative_humidity_pct": 60,
                "air_vpd_kpa": 1.2,
                "co2_enabled": False,
                "co2_ppm": 0,
            }
            current["capabilities"] = {
                "heater": False,
                "cooler": False,
                "exhaust_fan": True,
                "humidifier": False,
                "dehumidifier": False,
                "co2_doser": False,
            }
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

            def visible(text):
                return page.get_by_text(text, exact=True).and_(page.locator(":visible"))

            expect(visible("24 °C")).to_be_visible(timeout=12000)
            expect(visible("Outputs locked · actuator fault")).to_be_visible()
            expect(visible("Clock")).to_be_visible()
            navigate(page, "Processing")
            table = page.get_by_role("table", name="Control engine output comparison")
            expect(table).to_be_visible()
            expect(table.get_by_role("columnheader", name="ML Shadow", exact=True)).to_be_visible()
            expect(table.get_by_role("columnheader", name="Rule", exact=True)).to_be_visible()
            print("ENGINE_TABLE", name, table.inner_text(), flush=True)
            header = table.get_by_role("rowheader", name="Exhaust", exact=True)
            expect(header).to_have_count(1)
            row = header.locator("..")
            expect(row.get_by_role("cell")).to_have_text(["50%", "25%"])
            expect(visible("Decision levels · not physical output states")).to_be_visible()
            expect(visible("Active temperature goal")).to_be_visible()
            expect(visible("25 °C")).to_be_visible()
            expect(visible("Active humidity goal")).to_be_visible()
            expect(visible("Goal unmet · No equipment")).to_be_visible()
            navigate(page, "Safety")
            expect(visible("Outputs locked · actuator fault")).to_be_visible()
            expect(visible("Required sensor unusable")).to_be_visible()
            expect(visible("≥28°C")).to_be_visible()
            expect(visible("≤26°C")).to_be_visible()
            navigate(page, "Diagnostics")
            expect(page.get_by_role("heading", name="Diagnostics", exact=True)).to_be_visible()
            expect(visible("RTC clock")).to_be_visible()
            expect(visible("Release identity")).to_be_visible()
            expect(visible("Match")).to_be_visible(timeout=12000)
            expect(visible("IP address acquired")).to_be_visible(timeout=12000)
            phase = "offline"
            expect(visible("IP address acquired")).to_have_count(0, timeout=12000)
            expect(visible("Wi-Fi").locator("..").locator("dd")).to_have_text("Unavailable")
            navigate(page, "Dashboard")
            expect(visible("24 °C")).to_have_count(0)
            phase = "healthy"
            expect(visible("24 °C")).to_be_visible(timeout=12000)
            expect(visible("Outputs locked · actuator fault")).to_be_visible()
            navigate(page, "Diagnostics")
            expect(visible("IP address acquired")).to_be_visible(timeout=12000)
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
                context.route(
                    ORIGIN + "/api/v1/history/recent",
                    lambda route: route.fulfill(
                        status=200, body=history_fixture(), content_type="application/x-ndjson"
                    ),
                )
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
                    menu_button = dialog.get_by_role("button", name="BloomML", exact=True)
                    menu_button.focus()
                    expect(menu_button).to_be_focused()
                    page.keyboard.press("Escape")
                    expect(dialog).to_have_count(0)
                    print("MOBILE_MENU_ESCAPE_PASS", theme, flush=True)
                    expect(trigger).to_be_focused()
                    print("MOBILE_MENU_FOCUS_RETURN_PASS", theme, flush=True)
                    navigate(page, "Diagnostics")
                    expect(trigger).to_be_focused()
                    print("MOBILE_MENU_NAVIGATION_FOCUS_RETURN_PASS", theme, flush=True)
                else:
                    trigger.click()
                    expect(
                        page.get_by_role("button", name="Diagnostics", exact=True)
                    ).to_be_visible()
                    trigger.click()
                navigate(page, "Input")
                add_sensor(page, "Discovered sensors", "TP357-4455")
                add_sensor(page, "Onboard sensors", "SCD41")
                for tab, marker in [
                    ("Dashboard", "Temperature"),
                    ("Datalogger", "Recent SD records · current session"),
                    ("Input", "TP357-4455"),
                    ("Processing", "Decision levels · not physical output states"),
                    ("Output", "No outputs configured."),
                    ("Safety", "Lamp thermal protection"),
                    ("Diagnostics", "RTC clock"),
                    ("Network", "Wi-Fi status"),
                    ("Settings", "Configuration backup"),
                ]:
                    navigate(page, tab)
                    expect(page.get_by_role("heading", name=tab, exact=True)).to_be_visible()
                    expect(
                        page.get_by_text(marker, exact=True).and_(page.locator(":visible"))
                    ).to_be_visible(timeout=12000)
                    expect(page.get_by_role("tablist")).to_have_count(0)
                    if tab == "Datalogger":
                        expect(
                            page.get_by_role("img", name="SCD41 · Temperature history chart")
                        ).to_be_visible(timeout=12000)
                    if tab == "Output":
                        expect(
                            page.get_by_text("Shelly 1", exact=True).and_(page.locator(":visible"))
                        ).to_have_count(0)
                        expect(
                            page.get_by_role("button", name="Add output", exact=True)
                        ).to_be_visible()
                    if tab == "Diagnostics":
                        page.get_by_text("Output diagnostics and RF service", exact=True).click()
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
    assert cases == 36, cases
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


def history_fixture():
    rows = []
    for i, t in enumerate((0, 10000, 20000, 90000)):
        rows.append(
            json.dumps(
                {
                    "t": "s",
                    "v": 3,
                    "u": t,
                    "x": 0,
                    "scd": [1, 1, 24 + i, 50, 600 + i, 1000],
                    "tp": [0, 0, 0, 0],
                    "xm": [0, 0, 0, 0],
                }
            )
        )
    return "\n".join(rows) + "\n"


def run_history(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(
            viewport=viewport, accept_downloads=True, locale="en-GB", service_workers="block"
        )
        try:
            payloads = synthetic_payloads()
            routes = OfflineRoutes(assets, {p: lambda p=p: payloads[p] for p in payloads})
            context.route("**/*", routes.handle)
            raw = history_fixture()
            requests = []
            phase = "pending"

            def handle_history(route):
                nonlocal phase
                assert route.request.method == "GET"
                requests.append(phase)
                if phase == "pending":
                    if requests.count("pending") >= 7:
                        phase = "ready"
                    route.fulfill(status=503, body="SD history not ready")
                elif phase == "ready":
                    route.fulfill(status=200, body=raw, content_type="application/x-ndjson")
                elif phase == "empty":
                    route.fulfill(status=200, body="", content_type="application/x-ndjson")
                else:
                    route.fulfill(status=200, body="partial", content_type="application/x-ndjson")

            context.route(ORIGIN + "/api/v1/history/recent", handle_history)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            assert not requests
            navigate(page, "Datalogger")
            expect(page.get_by_role("heading", name="Datalogger", exact=True)).to_be_visible()
            chart = page.get_by_role("img", name="SCD41 · Temperature history chart")
            expect(chart).to_be_visible(timeout=12000)
            expect(page.get_by_role("img", name="SCD41 · Humidity history chart")).to_be_visible()
            expect(page.get_by_role("img", name="SCD41 · CO₂ history chart")).to_be_visible()
            expect(page.get_by_role("img", name="TP357 · Temperature history chart")).to_have_count(
                0
            )
            assert requests[:8] == ["pending"] * 7 + ["ready"], requests
            assert chart.locator("circle").count() == 4
            # A 70-second interval must break the line, not interpolate it.
            assert chart.locator("path").nth(1).get_attribute("d").count("M ") == 2
            page.get_by_role("combobox", name="History range").click()
            page.get_by_role("option", name="Last minute").click()
            expect(chart.locator("circle")).to_have_count(1)
            with page.expect_download() as downloaded:
                page.get_by_role("button", name="Export NDJSON").click()
            assert downloaded.value.path().read_bytes() == raw.encode()
            phase = "invalid"
            page.get_by_role("button", name="Refresh", exact=True).click()
            expect(
                page.get_by_text("Showing last loaded history · retrying", exact=True)
            ).to_be_visible()
            expect(chart).to_be_visible()
            phase = "empty"
            page.get_by_role("button", name="Refresh", exact=True).click()
            expect(page.get_by_text("No valid sensor samples in this range.")).to_be_visible()
            expect(chart).to_have_count(0)
            expect(page.get_by_role("button", name="Export NDJSON")).to_be_disabled()
            phase = "invalid"
            page.get_by_role("button", name="Refresh", exact=True).click()
            expect(page.get_by_text("History unavailable. Retrying automatically.")).to_be_visible()
            expect(chart).to_have_count(0)
            navigate(page, "Dashboard")
            count = len(requests)
            page.wait_for_timeout(1200)
            assert len(requests) == count
            routes.verify(errors)
            print("OFFLINE_DATALOGGER_PASS", name, requests, flush=True)
        finally:
            context.close()


def run_dialog(browser, assets):
    for name, viewport in VIEWPORTS.items():
        context = browser.new_context(viewport=viewport, locale="en-GB", service_workers="block")
        try:
            payloads = synthetic_payloads()
            routes = OfflineRoutes(
                assets, {path: lambda path=path: payloads[path] for path in payloads}
            )
            context.route("**/*", routes.handle)
            page = context.new_page()
            errors = []
            native_dialogs = []
            page.on("pageerror", lambda error: errors.append(str(error)))

            def reject_dialog(dialog):
                native_dialogs.append(dialog.type)
                dialog.dismiss()

            page.on("dialog", reject_dialog)
            page.goto(ORIGIN + "/", wait_until="domcontentloaded")
            navigate(page, "Input")
            add_sensor(page, "Discovered sensors", "TP357-4455")
            role = page.get_by_role("combobox", name="Role for TP357-4455")
            role.click()
            page.get_by_role("option", name="Inside", exact=True).click()
            remove = page.get_by_role("button", name="Remove TP357-4455", exact=True)
            dialog = page.get_by_role("alertdialog")
            remove.click()
            expect(dialog).to_be_visible()
            dialog.get_by_role("button", name="Cancel", exact=True).click()
            expect(dialog).to_have_count(0)
            expect(remove).to_be_focused()
            remove.click()
            expect(dialog).to_be_visible()
            page.keyboard.press("Escape")
            expect(dialog).to_have_count(0)
            expect(remove).to_be_visible()
            remove.click()
            dialog.get_by_role("button", name="Remove", exact=True).click()
            expect(dialog).to_have_count(0)
            expect(remove).to_have_count(0)
            expect(page.get_by_text("No sensors added.", exact=True)).to_be_visible()
            navigate(page, "Settings")
            draft = page.evaluate(
                "JSON.parse(localStorage.getItem('bloomml.native.ipo-draft.v1')).profile"
            )
            assert not any(d["locator"] == "ble:00:11:22:33:44:55" for d in draft["devices"])
            assert not any(s["sources"] for s in draft["signals"])
            assert not native_dialogs, native_dialogs
            routes.verify(errors)
            print("OFFLINE_SENSOR_DELETE_DIALOG_PASS", name, flush=True)
        finally:
            context.close()


def run_navigation(browser, assets):
    # Same native package, both supported entry paths, no physical access.
    for name, viewport in VIEWPORTS.items():
        for entry in ("/", "/native-admin.html"):
            context = browser.new_context(viewport=viewport, service_workers="block")
            try:
                payloads = synthetic_payloads()
                routes = OfflineRoutes(
                    {**assets, "/native-admin.html": assets["/"]},
                    {path: lambda path=path: payloads[path] for path in payloads},
                )
                context.route("**/*", routes.handle)
                page = context.new_page()
                errors = []
                page.on("pageerror", lambda error: errors.append(str(error)))
                page.goto(ORIGIN + entry, wait_until="domcontentloaded")
                heading = page.locator("header h1")
                expect(heading).to_have_text("Dashboard")
                for label in ("Input", "Output", "Processing", "Safety", "Settings"):
                    navigate(page, label)
                    expect(heading).to_have_text(label)
                    page.reload(wait_until="domcontentloaded")
                    expect(heading).to_have_text(label)
                    assert urlsplit(page.url).path == entry
                page.go_back()
                expect(heading).to_have_text("Safety")
                page.go_forward()
                expect(heading).to_have_text("Settings")
                page.goto(ORIGIN + entry + "#not-a-page")
                expect(heading).to_have_text("Dashboard")
                page.reload(wait_until="domcontentloaded")
                expect(heading).to_have_text("Dashboard")
                navigate(page, "Output")
                expect(heading).to_have_text("Output")
                assert urlsplit(page.url).path == entry
                routes.verify(errors)
                print("OFFLINE_NATIVE_NAVIGATION_PASS", name, entry, flush=True)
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
        choices=(
            "ipo",
            "inventory",
            "layout",
            "network",
            "dialog",
            "dashboard",
            "history",
            "owner_outputs",
            "navigation",
        ),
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
                "owner_outputs": run_owner_outputs,
                "inventory": run_inventory,
                "layout": run_layout,
                "dashboard": run_dashboard,
                "history": run_history,
                "navigation": run_navigation,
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
