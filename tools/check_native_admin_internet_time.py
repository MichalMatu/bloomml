import hashlib
import sys
from pathlib import Path

sys.path.insert(0, str(Path.cwd()))
from playwright.sync_api import expect, sync_playwright

from tools.check_native_admin_browser import (
    ORIGIN,
    VIEWPORTS,
    OfflineRoutes,
    load_assets,
    synthetic_payloads,
)

package = Path(sys.argv[1])
assets = load_assets(package, hashlib.sha256((package / "manifest.json").read_bytes()).hexdigest())
with sync_playwright() as pw:
    browser = pw.chromium.launch(channel="chrome", headless=True)
    try:
        for name, viewport in VIEWPORTS.items():
            ctx = browser.new_context(viewport=viewport, locale="pl-PL", service_workers="block")
            try:
                payloads = synthetic_payloads()
                network = payloads["/api/v1/network"]
                network.update(internet_time_enabled=True, ap_protected=True)
                offline = False
                pending = None
                posts = []
                errors = []
                routes = OfflineRoutes(
                    assets,
                    {
                        p: lambda p=p: None if offline and p == "/api/v1/network" else payloads[p]
                        for p in payloads
                    },
                )

                def route_handler(route):
                    global pending
                    req = route.request
                    if req.url == ORIGIN + "/api/v1/network/config" and req.method == "POST":
                        assert network["setup_access"] and network["configuration_available"]
                        assert req.post_data in ("internet_time on", "internet_time off")
                        assert req.headers.get("content-type") == "application/octet-stream"
                        posts.append(req.post_data)
                        pending = req.post_data.endswith(" on")
                        network["operation"] = "pending"
                        network["configuration_available"] = False
                        route.fulfill(status=202, body="Pending")
                    else:
                        routes.handle(route)

                ctx.route("**/*", route_handler)
                page = ctx.new_page()
                page.on("pageerror", lambda e: errors.append(str(e)))
                page.goto(ORIGIN + "/", wait_until="domcontentloaded")
                page.get_by_role("button", name="Network", exact=True).click()
                off = page.get_by_role("button", name="Disable internet time", exact=True)
                on = page.get_by_role("button", name="Enable internet time", exact=True)
                expect(off).to_be_enabled(timeout=12000)
                off.click()
                expect(off).to_be_disabled(timeout=12000)
                assert pending is False
                assert posts == ["internet_time off"]
                expect(
                    page.get_by_role("button", name="Save & Connect", exact=True)
                ).to_be_disabled()
                network.update(
                    internet_time_enabled=False, operation="saved", configuration_available=True
                )
                expect(on).to_be_enabled(timeout=12000)
                on.click()
                expect(on).to_be_disabled(timeout=12000)
                assert pending is True
                network.update(operation="failed", configuration_available=True)
                expect(on).to_be_enabled(timeout=12000)
                assert network["internet_time_enabled"] is False
                expect(
                    page.get_by_text(
                        "Network setting change failed. Check the current device state before retrying.",
                        exact=True,
                    )
                ).to_be_visible()
                expect(page.get_by_text("Connection trial failed.", exact=False)).to_have_count(0)
                on.click()
                expect(on).to_be_disabled(timeout=12000)
                network.update(
                    internet_time_enabled=True, operation="saved", configuration_available=True
                )
                expect(off).to_be_enabled(timeout=12000)
                expect(
                    page.get_by_text(
                        "Network setting change confirmed by the controller.", exact=True
                    )
                ).to_be_visible()
                make_open = page.get_by_role("button", name="Make open", exact=True)
                expect(make_open).to_be_enabled()
                offline = True
                page.get_by_role("button", name="Refresh", exact=True).click()
                expect(off).to_be_disabled(timeout=12000)
                expect(make_open).to_be_visible()
                expect(make_open).to_be_disabled()
                expect(
                    page.get_by_text("An open AP does not encrypt Wi-Fi traffic.", exact=False)
                ).to_have_count(0)
                offline = False
                page.get_by_role("button", name="Refresh", exact=True).click()
                expect(make_open).to_be_enabled(timeout=12000)
                network.update(setup_access=False, configuration_available=False)
                expect(off).to_be_disabled(timeout=12000)
                expect(make_open).to_have_count(0, timeout=12000)
                assert posts == ["internet_time off", "internet_time on", "internet_time on"]
                routes.verify(errors)
                print(
                    "OFFLINE_INTERNET_TIME_PENDING_CONFIRM_FAILURE_LAN_DENIAL_PASS",
                    name,
                    flush=True,
                )
            finally:
                ctx.close()
    finally:
        browser.close()
