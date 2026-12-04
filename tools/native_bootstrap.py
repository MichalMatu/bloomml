"""Operator-only private USB bootstrap; never run through a logged remote task."""

from __future__ import annotations

import argparse
import getpass
import hashlib
import ipaddress
import json
import secrets
import struct
import time
from datetime import UTC, datetime
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import serialization

READY = b"native bootstrap ready; UTC8 + length2 + BLM1"
ACCEPTED = b"native bootstrap received; read-only;"
REJECTED = b"native bootstrap rejected;"
PRIVATE = tuple(ipaddress.IPv4Network(x) for x in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"))


def private_ip(value: str) -> ipaddress.IPv4Address:
    ip = ipaddress.IPv4Address(value)
    if not any(ip in net for net in PRIVATE) or ip.packed[-1] in (0, 255):
        raise ValueError("invalid private IPv4")
    return ip


def encode_inventory(origin: str, targets: list[dict]) -> tuple[bytes, bytes]:
    own = private_ip(origin)
    if not 1 <= len(targets) <= 6:
        raise ValueError("expected 1 to 6 explicit channels")
    entries = bytearray()
    seen_endpoints = set()
    seen_channels = set()
    by_ip = {}
    by_mac = {}
    actuator = False
    for target in targets:
        ep = target["endpoint"]
        ip = private_ip(target["ip"])
        mac = bytes.fromhex(target["mac"].replace(":", ""))
        gen = target["generation"]
        component = target["component"]
        switch = target["actuator"]
        if (
            type(ep) is not int or not 0 <= ep < 65535 or ep in seen_endpoints
            or ip == own or len(mac) != 6 or not any(mac)
            or mac == b"\xff" * 6 or mac[0] & 1
            or type(gen) is not int or gen not in (3, 4)
            or type(component) is not int or not 0 <= component < 4
            or (gen == 3 and component != 0) or type(switch) is not bool
            or (mac, component) in seen_channels
            or (ip in by_ip and by_ip[ip] != (mac, gen))
            or (mac in by_mac and by_mac[mac] != (ip, gen))
        ):
            raise ValueError("invalid or conflicting channel")
        seen_endpoints.add(ep)
        seen_channels.add((mac, component))
        by_ip[ip] = (mac, gen)
        by_mac[mac] = (ip, gen)
        actuator |= switch
        entries.extend(struct.pack(">H4s6sBBB", ep, ip.packed, mac, gen, component, switch))
    if not actuator:
        raise ValueError("no actuator in inventory")
    return b"BLM1" + bytes([len(targets)]) + own.packed, bytes(entries)


def validate_identity(cert: bytes, key: bytes, origin: str) -> None:
    if not 1 <= len(cert) <= 4096 or not 1 <= len(key) <= 2048:
        raise ValueError("identity exceeds firmware bounds")
    leaf = x509.load_der_x509_certificate(cert)
    private = serialization.load_der_private_key(key, password=None)
    now = datetime.now(UTC)
    if not leaf.not_valid_before_utc <= now <= leaf.not_valid_after_utc:
        raise ValueError("certificate is outside validity interval")
    names = leaf.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    if private_ip(origin) not in names.get_values_for_type(x509.IPAddress):
        raise ValueError("certificate IP SAN mismatch")
    encoding = serialization.Encoding.DER
    fmt = serialization.PublicFormat.SubjectPublicKeyInfo
    if leaf.public_key().public_bytes(encoding, fmt) != private.public_key().public_bytes(encoding, fmt):
        raise ValueError("certificate/key mismatch")


def encode_frame(origin: str, targets: list[dict], cert: bytes, key: bytes,
                 password: str, salt: bytes) -> bytearray:
    prefix, entries = encode_inventory(origin, targets)
    validate_identity(cert, key, origin)
    if not 16 <= len(password.encode("utf-8")) <= 64 or len(salt) != 16 or not any(salt):
        raise ValueError("invalid password length or salt")
    digest = hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"), salt, 600000)
    if not any(digest):
        raise ValueError("invalid verifier")
    return bytearray(prefix + salt + digest + entries + struct.pack(">HH", len(cert), len(key)) + cert + key)


def wait_marker(port, marker: bytes, seconds: float) -> None:
    deadline = time.monotonic() + seconds
    buffer = bytearray()
    while time.monotonic() < deadline:
        buffer.extend(port.read(256))
        if REJECTED in buffer:
            raise RuntimeError("device rejected bootstrap")
        if marker in buffer:
            return
        if len(buffer) > 1024:
            del buffer[:-256]
    raise TimeoutError("device marker not received")


def send_frame(port, frame: bytearray) -> None:
    # UTC is read immediately before sending, not before operator input/KDF.
    prefix = struct.pack(">QH", int(time.time()), len(frame))
    if port.write(prefix) != len(prefix) or port.write(frame) != len(frame):
        raise RuntimeError("incomplete USB write")
    port.flush()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="exact operator-selected USB serial port")
    parser.add_argument("--inventory", required=True, type=Path, help="local JSON: origin and targets")
    parser.add_argument("--cert", required=True, type=Path, help="local DER leaf certificate")
    parser.add_argument("--key", required=True, type=Path, help="local DER private key")
    args = parser.parse_args()
    frame = None
    try:
        # Never pass passwords as arguments/environment or print the wire frame.
        inventory = json.loads(args.inventory.read_text())
        password = getpass.getpass("Unique panel password (16–64 UTF-8 bytes): ")
        if password != getpass.getpass("Repeat password: "):
            raise ValueError("password mismatch")
        frame = encode_frame(inventory["origin"], inventory["targets"], args.cert.read_bytes(),
                             args.key.read_bytes(), password, secrets.token_bytes(16))
        del password
        import serial

        # No deliberate reset, port discovery, flashing, or output command.
        port = serial.Serial(port=None, baudrate=115200, timeout=0.1, write_timeout=10)
        port.dtr = False
        port.rts = False
        port.port = args.port
        with port:
            print("Reset the isolated test device manually now; waiting for private boot marker.")
            wait_marker(port, READY, 60)
            send_frame(port, frame)
            wait_marker(port, ACCEPTED, 10)
            print("Private bootstrap accepted. Configure Wi-Fi separately using private console.")
    except (Exception, KeyboardInterrupt):
        # Redact all exception details; never dump potentially secret payloads.
        raise SystemExit("Bootstrap failed; no retry. Inspect local setup and reset device.") from None
    finally:
        if frame is not None:
            frame[:] = b"\0" * len(frame)


if __name__ == "__main__":
    main()
