"""Maintained offline IPO browser regression against a verified native-admin package."""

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


def ipo_roundtrip(page, name):
    page.get_by_role("button", name="IPO", exact=True).click()
    expect(page.get_by_text("Szkic offline · bez apply", exact=True)).to_be_visible()
    expect(
        page.get_by_text("Profil mieści się w aktualnych możliwościach referencyjnej mapy Mint.")
    ).to_be_visible()
    field = page.locator("#tp357_label")
    original = field.input_value()
    changed = "TP357 test offline " + name
    field.fill(changed)
    page.get_by_role("button", name="Dashboard", exact=True).click()
    page.get_by_role("button", name="IPO", exact=True).click()
    expect(field).to_have_value(changed)
    with page.expect_download() as info:
        page.get_by_role("button", name="Pobierz DeviceProfile v2", exact=True).click()
    draft = json.loads(info.value.path().read_bytes())
    assert draft["schema_version"] == 2 and draft["deployment_status"] == "draft_not_applied"
    assert next(x for x in draft["devices"] if x["id"] == "tp357")["label"] == changed
    assert tuple(len(draft[k]) for k in ("devices", "signals", "actuators", "links")) == (
        7,
        6,
        3,
        5,
    )
    page.get_by_role("button", name="Przywróć Mint", exact=True).click()
    expect(field).to_have_value(original)
    upload = page.locator('input[type="file"]')
    upload.set_input_files(
        {"name": "draft.json", "mimeType": "application/json", "buffer": json.dumps(draft).encode()}
    )
    expect(field).to_have_value(changed)
    upload.set_input_files(
        {"name": "bad.json", "mimeType": "application/json", "buffer": b"{invalid"}
    )
    expect(page.get_by_text("Import odrzucony.", exact=False)).to_be_visible()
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument(
        "--source-sha", required=True, help="Caller-supplied bundle source provenance"
    )
    parser.add_argument("--manifest-sha256", required=True)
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
            run_ipo(browser, assets)
        finally:
            browser.close()
    print("IPO_OFFLINE_REGRESSION_PASS_NO_DEVICE_CONTACT_NO_ACTIVATION")


if __name__ == "__main__":
    main()
