import hashlib
import ipaddress
import struct
from datetime import UTC, datetime, timedelta

import pytest
from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import NameOID

from tools.native_bootstrap import encode_frame, encode_inventory, send_frame, validate_identity

ORIGIN = "192.168.1.20"
TARGET = {"endpoint": 100, "ip": "192.168.1.10", "mac": "02:02:03:04:05:06",
          "generation": 4, "component": 0, "actuator": True}


def identity(ip=ORIGIN, expired=False):
    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "synthetic test")])
    now = datetime.now(UTC)
    cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name)
            .public_key(key.public_key()).serial_number(1)
            .not_valid_before(now - timedelta(days=2))
            .not_valid_after(now + timedelta(days=-1 if expired else 1))
            .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.IPv4Address(ip))]),
                           critical=False).sign(key, hashes.SHA256()))
    return (cert.public_bytes(serialization.Encoding.DER),
            key.private_bytes(serialization.Encoding.DER, serialization.PrivateFormat.PKCS8,
                              serialization.NoEncryption()))


def test_frame():
    cert, key = identity()
    salt = b"s" * 16
    password = "synthetic-only-password"
    frame = encode_frame(ORIGIN, [TARGET], cert, key, password, salt)
    assert frame[:9] == b"BLM1\x01\xc0\xa8\x01\x14"
    assert frame[9:25] == salt
    assert frame[25:57] == hashlib.pbkdf2_hmac("sha256", password.encode(), salt, 600000)
    assert struct.unpack(">H4s6sBBB", frame[57:72]) == (100, b"\xc0\xa8\x01\x0a",
                                                        b"\x02\x02\x03\x04\x05\x06", 4, 0, 1)
    assert struct.unpack(">HH", frame[72:76]) == (len(cert), len(key))
    assert frame[76:] == cert + key
    assert password.encode() not in frame

    class FakePort:
        data = bytearray()

        def write(self, payload):
            self.data.extend(payload)
            return len(payload)

        def flush(self):
            pass

    port = FakePort()
    send_frame(port, frame)
    assert struct.unpack(">H", port.data[8:10])[0] == len(frame)
    assert port.data[10:] == frame


@pytest.mark.parametrize("changes", [
    {"ip": ORIGIN}, {"ip": "8.8.8.8"}, {"endpoint": 65535}, {"mac": "ff:ff:ff:ff:ff:ff"},
    {"generation": 3, "component": 1}, {"actuator": False},
])
def test_bad_target(changes):
    with pytest.raises(ValueError):
        encode_inventory(ORIGIN, [TARGET | changes])


def test_identity_rejection():
    cert, key = identity()
    _, unrelated = identity()
    with pytest.raises(ValueError):
        validate_identity(cert, unrelated, ORIGIN)
    with pytest.raises(ValueError):
        validate_identity(cert, key, "192.168.1.21")
    with pytest.raises(ValueError):
        validate_identity(*identity(expired=True), ORIGIN)
    with pytest.raises(ValueError):
        encode_inventory(ORIGIN, [TARGET, TARGET])
