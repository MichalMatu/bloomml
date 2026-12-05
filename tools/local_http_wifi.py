"""Operator-only Wi-Fi setup for the isolated local HTTP panel.

Run interactively on the attached Mac, never as a logged agent task.
"""

import getpass
import ipaddress
import re
import sys
import time

PORT = "/dev/cu.usbserial-130"
READY = b"wifi private input ready; send one frame followed by LF"
QUEUED = b"wifi provisioning queued"
PANEL = re.compile(rb"Panel: http://([0-9.]{7,15})/")


def encode_frame(ssid: str, password: str) -> bytearray:
    name = ssid.encode("utf-8")
    secret = password.encode("ascii")
    if not 1 <= len(name) <= 32 or b"\0" in name:
        raise ValueError("Invalid SSID")
    if not 8 <= len(secret) <= 63 or any(c < 32 or c > 126 for c in secret):
        raise ValueError("Invalid WPA2 passphrase")
    return bytearray(name.hex() + " " + secret.hex() + "\n", "ascii")


def wait_for(port, predicate, timeout: float):
    deadline = time.monotonic() + timeout
    buffer = bytearray()
    while time.monotonic() < deadline:
        buffer.extend(port.read(256))
        if b"wifi provisioning rejected" in buffer or b"wifi provisioning unavailable" in buffer:
            raise RuntimeError("Device rejected Wi-Fi setup")
        result = predicate(buffer)
        if result:
            return result
        if len(buffer) > 2048:
            del buffer[:-256]
    raise TimeoutError("Expected device response not received")


def write_exact(port, data: bytes | bytearray) -> None:
    if port.write(data) != len(data):
        raise RuntimeError("Incomplete serial write")
    port.flush()


def provision(port, frame: bytearray) -> str:
    write_exact(port, b"wifi provision\n")
    wait_for(port, lambda data: READY in data, 10)
    write_exact(port, frame)
    frame[:] = b"\0" * len(frame)

    # The panel may start before another read; retain both markers in one wait.
    def address(data):
        match = PANEL.search(data)
        if QUEUED in data and match:
            return str(ipaddress.IPv4Address(match.group(1).decode("ascii")))
        return None

    return wait_for(port, address, 60)


def main() -> None:
    if not sys.stdin.isatty() or not sys.stderr.isatty():
        raise SystemExit("Run interactively in the local Mac terminal.")
    frame = None
    try:
        import serial

        ssid = input("Wi-Fi SSID: ")
        password = getpass.getpass("Wi-Fi password: ")
        frame = encode_frame(ssid, password)
        del password, ssid
        port = serial.Serial(
            port=None, baudrate=115200, timeout=0.1, write_timeout=5, exclusive=True
        )
        port.dtr = False
        port.rts = False
        port.port = PORT
        with port:
            port.reset_input_buffer()
            ip = provision(port, frame)
        print(f"Panel: http://{ip}/")
    except (Exception, KeyboardInterrupt):
        raise SystemExit(
            "Wi-Fi setup failed. Reset the isolated controller before retrying."
        ) from None
    finally:
        if frame is not None:
            frame[:] = b"\0" * len(frame)


if __name__ == "__main__":
    main()
