import pytest

from tools.local_http_wifi import encode_frame, provision


def test_frame():
    assert encode_frame("Test", "password") == b"54657374 70617373776f7264\n"


@pytest.mark.parametrize(
    "ssid,password",
    [
        ("", "password"),
        ("a" * 33, "password"),
        ("x", "short"),
        ("x", "password\n"),
        ("x", "abcdefgh" * 8),
    ],
)
def test_bad_input(ssid, password):
    with pytest.raises(ValueError):
        encode_frame(ssid, password)


def test_provision():
    class Port:
        writes = []
        replies = iter(
            [
                b"wifi private input ready; send one frame followed by LF",
                b"wifi provisioning queued\r\nPanel: http://192.168.1.20/",
            ]
        )

        def write(self, data):
            self.writes.append(bytes(data))
            return len(data)

        def flush(self):
            pass

        def read(self, size):
            return next(self.replies)

    frame = encode_frame("Test", "password")
    port = Port()
    assert provision(port, frame) == "192.168.1.20"
    assert port.writes[0] == b"wifi provision\n"
    assert not any(frame)
