"""Explicit, isolated RF lab installer. Never invoked by normal flash.

Preserve bootloader, partition table and NVS. Only the exact factory
application may be replaced. No RF, relay or configuration commands.
"""

import argparse
import fcntl
import json
import os
import re
import stat
import subprocess
import time
import urllib.error
import urllib.request
from pathlib import Path

from tools.native_admin_assets import source_fingerprint
from tools.rf_lab_deployment_transaction import deploy
from tools.rf_lab_image_admission import admit, digest, require

ROOT = Path(__file__).resolve().parents[1]
PORT = "/dev/cu.usbserial-110"
TTY = "/dev/tty.usbserial-110"
REGISTERED_MAC = "a0:85:e3:f9:fc:14"
BASE = "http://192.168.0.19"
MAX_HTTP = 262144


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def verify_runtime(network, status, *, candidate):
    require(
        network["configured_mode"] == network["active_mode"] == "ap_sta"
        and network["sta_ip"] == "192.168.0.19",
        "unexpected network",
    )
    require(
        status["kind"] == "bloomml.native-status" and status["schema_version"] == 1,
        "unexpected status contract",
    )
    supervisor = status["supervisor"]
    decision = status["cycle"]["decision"]
    require(
        supervisor["mode"] == "boot_locked" and supervisor["output_ready"] is False,
        "outputs not locked",
    )
    require(
        decision["mode"] == "ml_shadow" and decision["authoritative_ml"] is False,
        "ML authority mismatch",
    )
    boot_id = status["boot_id"]
    require(
        isinstance(boot_id, str) and re.fullmatch(r"[0-9a-f]{16}", boot_id) is not None,
        "missing boot evidence",
    )
    if candidate:
        require(type(network["internet_time_enabled"]) is bool, "time setting absent")
    return boot_id


def guarded_environment(args):
    required = {
        "BLOOMML_LOCAL_HTTP": "1",
        "BLOOMML_LOCAL_RF_MAINTENANCE": "1",
        "BLOOMML_LAB_RF_SERVICE": "1",
        "GROWBOX_RF433_LOOPBACK_ENABLED": "1",
        "BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE": "1",
        "BLOOMML_RF_LAB_INSTALL_APPROVED": "1",
        "PORT": PORT,
        "GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED": "0",
        "GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED": "0",
        "GROWBOX_RF433_REMOTE_CAPTURE_ENABLED": "0",
        "GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED": "1",
        "GROWBOX_EINK_DISPLAY_ENABLED": "1",
    }
    for key, value in required.items():
        require(os.environ.get(key) == value, f"invalid lab environment: {key}")
    for key in (
        "BLOOMML_LAB_SHELLY_READONLY",
        "BLOOMML_LAB_NATIVE_HTTP_COMPILE",
        "BLOOMML_LAB_NATIVE_HTTPS_COMPILE",
        "BLOOMML_LAB_NATIVE_COMMISSIONING",
    ):
        require(os.environ.get(key, "0") == "0", f"incompatible profile: {key}")
    require(args.target_mac == REGISTERED_MAC, "registered target MAC mismatch")
    require(Path(args.idf_python).is_absolute(), "absolute IDF interpreter required")


def verify_bundle(root, manifest):
    package = root / "package"
    packed = (package / "manifest.json").read_bytes()
    require(digest(packed) == manifest["assets_manifest_sha256"], "asset manifest mismatch")
    package_manifest = json.loads(packed)
    assets = package_manifest["assets"]
    require(len(assets) == 8 and len({a["path"] for a in assets}) == 8, "invalid asset inventory")
    image = (root / "growbox_ml_controller.bin").read_bytes()
    if "frontend_source_sha256" in package_manifest:
        fingerprint = package_manifest["frontend_source_sha256"]
        require(
            isinstance(fingerprint, str) and re.fullmatch(r"[0-9a-f]{64}", fingerprint),
            "invalid frontend source",
        )
        require(
            fingerprint.encode() in image and digest(packed).encode() in image,
            "embedded release identity mismatch",
        )
    for asset in assets:
        path = (package / asset["path"]).resolve()
        require(path.is_relative_to(package.resolve()), "invalid asset path")
        data = path.read_bytes()
        require(digest(data) == asset["sha256"] and data in image, "embedded asset mismatch")
    return assets


class LabBackend:
    def __init__(self, args):
        self.args = args
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
        self.before_boot = None
        self.candidate_boot = None

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=ROOT, timeout=30, text=True).strip()

    def exact_files(self):
        a = self.args
        admit(
            a.candidate,
            a.rollback,
            a.source,
            a.image_sha,
            a.rollback_source,
            a.rollback_sha,
            a.partition_sha,
        )
        candidate_package = json.loads((a.candidate / "package/manifest.json").read_text())
        require(
            candidate_package.get("frontend_source_sha256") == source_fingerprint(ROOT / "web"),
            "candidate frontend source mismatch",
        )
        for root in (a.candidate, a.rollback):
            verify_bundle(root, json.loads((root / "manifest.json").read_text()))

    def exclusive(self):
        require(stat.S_ISCHR(os.stat(PORT).st_mode), "registered device absent")
        result = subprocess.run(["lsof", PORT, TTY], capture_output=True, text=True, timeout=10)
        require(
            result.returncode == 1 and not result.stdout.strip() and not result.stderr.strip(),
            "serial access is busy or cannot be verified",
        )

    def serial(self, *args):
        self.exclusive()
        cmd = [
            self.args.idf_python,
            "-m",
            "esptool",
            "--chip",
            "esp32s3",
            "--port",
            PORT,
            "--baud",
            "115200",
            *args,
        ]
        result = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
        output = result.stdout + result.stderr
        if result.returncode:
            print(output, flush=True)
            result.check_returncode()
        require(
            "ESP32-S3" in output and f"MAC: {self.args.target_mac}" in output,
            "registered chip identity mismatch",
        )

    def identify(self):
        self.serial("chip_id")

    def read(self, path, *, gzip=False):
        headers = {"Cache-Control": "no-cache", "Connection": "close"}
        if gzip:
            headers["Accept-Encoding"] = "gzip"
        with self.opener.open(
            urllib.request.Request(BASE + path, headers=headers), timeout=5
        ) as res:
            data = res.read(MAX_HTTP + 1)
            require(len(data) <= MAX_HTTP, "oversize response")
            return data

    def get(self, path):
        return json.loads(self.read(path))

    def runtime(self, *, candidate):
        return verify_runtime(
            self.get("/api/v1/network"), self.get("/api/v1/status"), candidate=candidate
        )

    def verify_image(self, root):
        self.identify()
        self.serial(
            "verify_flash",
            "0x8000",
            str(root / "partition-table.bin"),
            "0x10000",
            str(root / "growbox_ml_controller.bin"),
        )

    def write(self, root):
        self.exact_files()
        self.identify()
        self.serial(
            "--before",
            "default_reset",
            "--after",
            "hard_reset",
            "write_flash",
            "0x10000",
            str(root / "growbox_ml_controller.bin"),
        )

    def preflight(self):
        guarded_environment(self.args)
        a = self.args
        require(self.git("rev-parse", "HEAD") == a.source, "source not checked out")
        require(not self.git("status", "--porcelain"), "unclean source")
        require(
            self.git("ls-remote", "origin", "refs/heads/main").split()[0] == a.source,
            "remote source mismatch",
        )
        self.exact_files()
        self.before_boot = self.runtime(candidate=False)
        self.verify_image(a.rollback)
        print("RF_LAB_PREFLIGHT_EXACT_BASELINE_PASS", flush=True)

    def write_candidate(self):
        self.write(self.args.candidate)

    def verify_candidate(self):
        self.verify_image(self.args.candidate)

    def write_rollback(self):
        self.write(self.args.rollback)

    def verify_rollback(self):
        self.verify_image(self.args.rollback)

    def qualify(self, root, *, candidate):
        # Wait only for boot/network transport; never retry a contradictory
        # safety state, wrong asset, unexpected HTTP status or schema.
        last = None
        for _ in range(12):
            try:
                boot = self.runtime(candidate=candidate)
                require(boot != self.before_boot, "no new boot evidence")
                if not candidate and self.candidate_boot is not None:
                    require(boot != self.candidate_boot, "rollback boot not established")
                if candidate:
                    self.candidate_boot = boot
                break
            except (TimeoutError, ConnectionError, urllib.error.URLError) as exc:
                if isinstance(exc, urllib.error.HTTPError):
                    raise
                last = exc
                time.sleep(2)
        else:
            raise RuntimeError("local panel did not recover") from last
        manifest = json.loads((root / "manifest.json").read_text())
        for asset in verify_bundle(root, manifest):
            path = "/" if asset["path"] == "native-admin.html" else "/" + asset["path"]
            data = self.read(path, gzip=True)
            require(digest(data) == asset["sha256"], "live asset mismatch")
        try:
            self.read("/api/v1/sockets")
        except urllib.error.HTTPError as error:
            require(error.code == 403, "unexpected unarmed socket response")
        else:
            raise ValueError("unarmed socket route unexpectedly available")
        require(self.runtime(candidate=candidate) == boot, "boot changed during qualification")
        print(
            "RF_LAB_LOCKED_BOOT_AND_ASSETS_PASS",
            "candidate" if candidate else "rollback",
            flush=True,
        )

    def qualify_candidate(self):
        self.qualify(self.args.candidate, candidate=True)

    def qualify_rollback(self):
        self.qualify(self.args.rollback, candidate=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("candidate", "rollback"):
        parser.add_argument("--" + name, type=Path, required=True)
    for name in (
        "source",
        "image-sha",
        "rollback-source",
        "rollback-sha",
        "partition-sha",
        "target-mac",
        "idf-python",
    ):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    guarded_environment(args)
    for name in ("candidate", "rollback"):
        path = getattr(args, name).resolve()
        require(path.is_relative_to(ROOT / "build"), "artifact outside lab build directory")
        setattr(args, name, path)
    # One cooperating installer per repository. Serial checks and the exact
    # registered chip/baseline are additionally mandatory.
    with (ROOT / "build" / ".rf-lab-install.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        deploy(LabBackend(args))


if __name__ == "__main__":
    main()
