"""Synthetic local network browser acceptance; run after native-admin build."""

from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright

root = Path(__file__).resolve().parents[1]
artifacts = root / "build/wifi-browser-qualification"
artifacts.mkdir(parents=True, exist_ok=True)


class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass


server = ThreadingHTTPServer(
    ("127.0.0.1", 0), partial(Quiet, directory=root / "web/dist-native-admin")
)
Thread(target=server.serve_forever, daemon=True).start()
url = f"http://127.0.0.1:{server.server_port}/native-admin.html"
try:
    with sync_playwright() as pw:
        chrome = Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
        options = {"executable_path": str(chrome)} if chrome.is_file() else {}
        browser = pw.chromium.launch(headless=True, **options)
        for width, height in [(390, 844), (1440, 900)]:
            for theme in ["light", "dark"]:
                context = browser.new_context(
                    viewport={"width": width, "height": height}, color_scheme=theme
                )
                page = context.new_page()
                errors = []
                page.on("pageerror", lambda e: errors.append(str(e)))
                status = {
                    "schema_version": 1,
                    "configured_mode": "ap",
                    "active_mode": "ap",
                    "sta_ip": None,
                    "ap_ip": "192.168.4.1",
                    "configuration_available": True,
                    "setup_access": True,
                    "ap_protected": False,
                    "operation": "idle",
                }
                scan = {"state": "idle", "networks": []}
                posts = []

                def network(route):
                    if route.request.method != "GET":
                        raise AssertionError("Unexpected network status write")
                    route.fulfill(json=status)

                def scan_route(route):
                    if route.request.method == "POST":
                        posts.append("scan")
                        scan.update(
                            state="ready",
                            networks=[
                                {"ssid_hex": "546573742d57694669", "rssi": -42, "supported": True}
                            ],
                        )
                        route.fulfill(status=202, body="Pending")
                    else:
                        route.fulfill(json=scan)

                def configure(route):
                    body = route.request.post_data
                    posts.append(body)
                    if body == "ap_password":
                        status.update(operation="saved", ap_protected=False)
                    elif body == "ap_password synthetic-ap":
                        status.update(operation="saved", ap_protected=True)
                    else:
                        status.update(operation="failed")
                    route.fulfill(status=202, body="Pending")

                page.route(
                    "**/api/v1/status", lambda route: route.fulfill(status=503, body="Offline")
                )
                page.route("**/api/v1/network", network)
                page.route("**/api/v1/network/scan", scan_route)
                page.route("**/api/v1/network/config", configure)
                page.goto(url)
                page.get_by_role("button", name="Network", exact=True).click()
                expect(page.get_by_role("heading", name="Network", exact=True)).to_be_visible()
                expect(page.get_by_role("button", name="Save & Connect")).to_be_enabled(
                    timeout=8000
                )
                expect(page.locator("html")).to_have_class(theme)
                page.locator("#wifi-mode").click()
                page.get_by_role("option", name="AP + STA — both networks", exact=True).click()
                expect(page.locator("#wifi-password")).to_have_count(0)
                expect(page.get_by_role("button", name="Save & Connect")).to_be_disabled()
                expect(page.get_by_role("button", name="Make open")).to_have_count(0)
                page.locator("#ap-password").fill("synthetic-ap")
                page.get_by_role("button", name="Save password").click()
                expect(page.get_by_role("button", name="Make open")).to_be_visible(timeout=10000)
                expect(page.locator("#ap-password")).to_have_value("")
                page.get_by_role("button", name="Scan networks").click()
                expect(
                    page.get_by_text("Select a compatible network or enter SSID manually.")
                ).to_be_visible(timeout=10000)
                page.locator("#wifi-network").click()
                page.get_by_role("option", name="Test-WiFi · -42 dBm").click()
                expect(page.locator("#wifi-password")).to_be_visible()
                page.locator("#wifi-password").fill("synthetic123")
                page.get_by_role("button", name="Save & Connect").click()
                expect(
                    page.get_by_text(
                        "Connection trial failed. Previous configuration retained; retry on the setup AP."
                    )
                ).to_be_visible(timeout=10000)
                assert posts == [
                    "ap_password synthetic-ap",
                    "scan",
                    "ap_sta 546573742d57694669 73796e746865746963313233",
                ], posts
                expect(page.locator("#wifi-password")).to_have_value("")
                assert page.evaluate(
                    "document.documentElement.scrollWidth <= window.innerWidth + 1"
                ), "horizontal overflow"
                page.screenshot(
                    path=str(artifacts / f"network-{width}-{theme}.png"), full_page=True
                )
                page.get_by_role("button", name="Make open").click()
                expect(page.locator("#wifi-password")).to_have_count(0, timeout=10000)
                expect(page.get_by_role("button", name="Save & Connect")).to_be_disabled()
                expect(page.get_by_role("button", name="Make open")).to_have_count(0)
                assert posts[-1] == "ap_password"
                # Change mode and verify hidden inputs, then simulate LAN access.
                page.locator("#wifi-mode").click()
                page.get_by_role("option", name="AP — local network only", exact=True).click()
                expect(page.locator("#wifi-password")).to_have_count(0)
                status.update(
                    configured_mode="sta",
                    active_mode="sta",
                    sta_ip="192.168.1.20",
                    ap_ip=None,
                    setup_access=False,
                    configuration_available=False,
                )
                expect(
                    page.get_by_text("Network changes are available only from the device AP.")
                ).to_be_visible(timeout=10000)
                expect(page.get_by_role("button", name="Save & Connect")).to_have_count(0)
                expect(page.locator("#wifi-password")).to_have_count(0)
                expect(page.get_by_role("button", name="Scan networks")).to_have_count(0)
                expect(page.locator("#ap-password")).to_have_count(0)
                assert len(posts) == 4
                assert not errors, errors
                print(
                    f"BROWSER_PASS {width}x{height} {theme}: open AP, set/remove password, scan, failed save, secret cleared, AP-only write, no overflow"
                )
                context.close()
        browser.close()
finally:
    server.shutdown()
