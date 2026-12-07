"""Wi-Fi HIL evidence runner using the existing local HTTP AP API.

No network reconfiguration of the host, credential readback, UART writes,
proxy, production firmware change or remote admission override.
"""

import argparse
import http.client
import ipaddress
import json
import re
import secrets
import time
from dataclasses import dataclass

AP = "192.168.4.1"
MODES = {"ap", "sta", "ap_sta"}
OPERATIONS = {"idle", "pending", "saved", "failed"}
MAX_RESPONSE = 262144


class LabError(RuntimeError):
    """Fixed diagnostic message; never include private HTTP bodies."""


def require(condition, message):
    if not condition:
        raise LabError(message)


def ipv4(value):
    if value is None:
        return None
    require(isinstance(value, str), "invalid IPv4 value")
    try:
        address = ipaddress.IPv4Address(value)
    except ValueError:
        raise LabError("invalid IPv4 address") from None
    require(not address.is_unspecified and not address.is_multicast, "invalid IPv4 address")
    return str(address)


@dataclass(frozen=True)
class Snapshot:
    boot: str
    configured: str
    active: str
    sta: str | None
    ap: str | None
    protected: bool
    setup: bool
    available: bool
    operation: str
    internet_time: bool

    @classmethod
    def decode(cls, network, status):
        require(network["schema_version"] == 1, "network schema mismatch")
        require(
            status["kind"] == "bloomml.native-status" and status["schema_version"] == 1,
            "status schema mismatch",
        )
        require(
            status["supervisor"]["mode"] == "boot_locked"
            and status["supervisor"]["output_ready"] is False,
            "outputs not locked",
        )
        decision = status["cycle"]["decision"]
        require(
            decision["mode"] == "ml_shadow" and decision["authoritative_ml"] is False,
            "ML authority mismatch",
        )
        boot = status["boot_id"]
        require(isinstance(boot, str) and re.fullmatch(r"[0-9a-f]{16}", boot), "invalid boot")
        configured, active = network["configured_mode"], network["active_mode"]
        require(configured in MODES and active in MODES, "invalid mode")
        sta, ap = ipv4(network["sta_ip"]), ipv4(network["ap_ip"])
        require(ap in (None, AP), "unexpected AP address")
        flags = tuple(
            network[key]
            for key in (
                "ap_protected",
                "setup_access",
                "configuration_available",
                "internet_time_enabled",
            )
        )
        require(all(type(flag) is bool for flag in flags), "invalid network flag")
        protected, setup, available, internet_time = flags
        require(not setup or ap is not None, "invalid setup access")
        require(not available or setup, "invalid configuration admission")
        require(active != "ap" or sta is None, "AP-only has station address")
        require(active != "sta" or ap is None, "STA-only has AP address")
        operation = network["operation"]
        require(operation in OPERATIONS, "invalid operation")
        return cls(
            boot, configured, active, sta, ap, protected, setup, available, operation, internet_time
        )

    def state(self):
        return {key: getattr(self, key) for key in self.__dataclass_fields__}


class Http:
    """Direct HTTP only; AP calls require an explicitly bound local AP address."""

    def __init__(self, address, source=None):
        self.address = ipv4(address)
        require(self.address is not None, "missing address")
        self.source = ipv4(source)
        if self.address == AP:
            require(self.source is not None, "explicit AP client address required")
            subnet = ipaddress.IPv4Network("192.168.4.0/24")
            require(
                ipaddress.IPv4Address(self.source) in subnet
                and self.source not in ("192.168.4.0", AP, "192.168.4.255"),
                "invalid AP client address",
            )

    def request(self, method, path, body=None):
        require(
            method == "GET"
            and path in ("/api/v1/network", "/api/v1/status")
            or method == "POST"
            and path == "/api/v1/network/config"
            and self.address == AP
            and self.source is not None,
            "request outside Wi-Fi Lab scope",
        )
        connection = http.client.HTTPConnection(
            self.address,
            80,
            timeout=4,
            source_address=(self.source, 0) if self.source else None,
        )
        try:
            headers = {"Cache-Control": "no-cache", "Connection": "close"}
            if method == "POST":
                headers.update(
                    {"Origin": "http://" + AP, "Content-Type": "application/octet-stream"}
                )
            connection.request(method, path, body=body, headers=headers)
            response = connection.getresponse()
            data = response.read(MAX_RESPONSE + 1)
            require(len(data) <= MAX_RESPONSE, "oversize HTTP response")
            if method == "POST":
                require(response.status == 202, "configuration not accepted")
                return None
            require(
                response.status == 200
                and "application/json" in response.getheader("Content-Type", ""),
                "unexpected HTTP response",
            )
            return json.loads(data)
        finally:
            connection.close()

    def snapshot(self):
        # Bracket network evidence with boot/safety status, not merely uptime.
        first = self.request("GET", "/api/v1/status")
        network = self.request("GET", "/api/v1/network")
        last = self.request("GET", "/api/v1/status")
        before, after = Snapshot.decode(network, first), Snapshot.decode(network, last)
        require(before == after, "boot changed during snapshot")
        return after


def preflight(ap, lan, boot):
    baseline, direct = lan.snapshot(), ap.snapshot()
    require(baseline.boot == direct.boot == boot, "wrong or changed boot")
    require(
        baseline.configured == direct.configured == "ap_sta"
        and baseline.active == direct.active == "ap_sta"
        and baseline.sta == direct.sta == lan.address
        and baseline.ap == direct.ap == AP,
        "AP+STA baseline missing",
    )
    require(baseline.protected and direct.protected, "protected AP required")
    require(
        not baseline.setup and not baseline.available and direct.setup and direct.available,
        "AP/LAN admission mismatch",
    )
    require(
        baseline.operation == direct.operation == "idle"
        or baseline.operation == direct.operation == "saved",
        "baseline must be a settled successful state",
    )
    require(baseline.internet_time == direct.internet_time, "inconsistent time setting")
    return direct


def check_rollback_step(baseline, sample):
    require(sample.boot == baseline.boot, "unexpected reboot")
    require(sample.configured == baseline.configured, "saved mode changed")
    require(sample.ap == AP and sample.protected and sample.setup, "AP recovery path lost")
    require(sample.internet_time == baseline.internet_time, "time preference changed")
    require(sample.operation != "saved" or sample == baseline, "unexpected saved operation")


def rollback(ap, lan, boot, emit, now=time.monotonic, sleep=time.sleep):
    baseline = preflight(ap, lan, boot)
    emit("BASELINE", baseline.state())
    # Random test-only SSID and password; do not print or accept real credentials.
    name = "BloomML-Lab-Missing-" + secrets.token_hex(5)
    body = "ap_sta " + name.encode().hex() + " " + secrets.token_hex(12).encode().hex()
    ap.request("POST", "/api/v1/network/config", body.encode("ascii"))
    emit("CANDIDATE_ACCEPTED", {})
    deadline = now() + 85
    pending = lost_station = failed = False
    stable = 0
    while now() < deadline:
        try:
            sample = ap.snapshot()
        except (OSError, http.client.HTTPException):
            # A temporary HTTP transport interruption is not an observed state.
            stable = 0
            sleep(1)
            continue
        check_rollback_step(baseline, sample)
        require(sample.sta in (None, baseline.sta), "unexpected station address")
        require(not pending or sample.operation != "saved", "candidate unexpectedly saved")
        require(not failed or sample.operation == "failed", "terminal operation changed")
        emit("AP_SAMPLE", sample.state())
        pending |= sample.operation == "pending"
        lost_station |= sample.sta is None
        failed |= sample.operation == "failed"
        recovered = (
            pending
            and lost_station
            and failed
            and sample.operation == "failed"
            and sample.active == "ap_sta"
            and sample.sta == baseline.sta
            and sample.available
        )
        if recovered:
            try:
                other = lan.snapshot()
            except (OSError, http.client.HTTPException):
                stable = 0
                sleep(1)
                continue
            require(
                other.boot == boot
                and other.configured == other.active == "ap_sta"
                and other.sta == baseline.sta
                and other.ap == AP
                and other.protected
                and other.internet_time == baseline.internet_time
                and other.operation == "failed"
                and not other.setup
                and not other.available,
                "LAN recovery inconsistent",
            )
            stable += 1
            if stable >= 3:
                emit("ROLLBACK_SCOPED_PASS", {"boot": boot, "stable_samples": stable})
                return
        else:
            stable = 0
        sleep(1)
    raise LabError("rollback not fully observed; no automatic retry or write")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--scenario", choices=("observe", "preflight", "rollback"), default="observe"
    )
    parser.add_argument("--sta-address", required=True)
    parser.add_argument("--expected-boot", required=True)
    parser.add_argument("--ap-source")
    parser.add_argument("--isolated-fixture-approved", action="store_true")
    args = parser.parse_args()
    require(re.fullmatch(r"[0-9a-f]{16}", args.expected_boot), "invalid expected boot")
    lan = Http(args.sta_address)
    require(lan.address != AP, "STA address must differ from AP")

    def emit(event, data):
        print(json.dumps({"event": event, **data}, sort_keys=True), flush=True)

    try:
        if args.scenario == "observe":
            sample = lan.snapshot()
            require(sample.boot == args.expected_boot, "wrong boot")
            require(not sample.setup and not sample.available, "LAN setup access unexpected")
            emit("LAN_OBSERVATION", sample.state())
        else:
            require(args.ap_source, "AP client interface unavailable; no mutation")
            ap = Http(AP, args.ap_source)
            if args.scenario == "preflight":
                emit("AP_PREFLIGHT", preflight(ap, lan, args.expected_boot).state())
            else:
                require(args.isolated_fixture_approved, "isolated fixture approval required")
                rollback(ap, lan, args.expected_boot, emit)
    except (LabError, OSError, http.client.HTTPException, ValueError, KeyError, TypeError):
        raise SystemExit(
            "Wi-Fi Lab did not qualify; inspect last sanitized evidence. No retry."
        ) from None


if __name__ == "__main__":
    main()
