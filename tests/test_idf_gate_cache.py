"""Focused tests for gate path ownership and cache identity."""

import importlib.util
from pathlib import Path

import pytest

SPEC = importlib.util.spec_from_file_location(
    "idf_gate_cache", Path(__file__).resolve().parents[1] / "scripts/idf_gate_cache.py"
)
gate = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(gate)


def test_gate_paths_and_aliases(tmp_path, monkeypatch):
    monkeypatch.setattr(gate, "ROOT", tmp_path)
    assert (
        gate.checked_paths("build/idf-gate", "build/idf-gate/sdkconfig")[0]
        == tmp_path / "build/idf-gate"
    )
    for path in (".", "/", "build", "build/idf-local-http-wifi", "build/../build/idf-gate"):
        with pytest.raises(ValueError):
            gate.checked_paths(path, path + "/sdkconfig")
    with pytest.raises(ValueError):
        gate.checked_paths("build/idf-gate", "sdkconfig")
    (tmp_path / "build").mkdir()
    (tmp_path / "build/idf-gate").symlink_to(tmp_path, target_is_directory=True)
    with pytest.raises(ValueError):
        gate.checked_paths("build/idf-gate", "build/idf-gate/sdkconfig")


def test_cache_change_and_missing_metadata(tmp_path):
    sdk = tmp_path / "sdkconfig"
    cache = tmp_path / "CMakeCache.txt"
    assert gate.cache_state(tmp_path, sdk, "key") is None
    sdk.write_text("a")
    cache.write_text("b")
    first = gate.cache_state(tmp_path, sdk, "key")
    assert first == gate.cache_state(tmp_path, sdk, "key")
    assert first != gate.cache_state(tmp_path, sdk, "other")
    sdk.write_text("changed")
    assert first != gate.cache_state(tmp_path, sdk, "key")
    sdk.write_text("a")
    cache.write_text("changed")
    assert first != gate.cache_state(tmp_path, sdk, "key")


def test_sdk_archive_identity(tmp_path, monkeypatch):
    monkeypatch.setattr(gate, "output", lambda *args: "GIT_DIR\nGIT_WORK_TREE")
    source = tmp_path / "source.c"
    source.write_text("first")
    first = gate.sdk_identity(tmp_path)
    assert first[0] == "installed-tree"
    assert first == gate.sdk_identity(tmp_path)
    source.write_text("different")
    assert first != gate.sdk_identity(tmp_path)


def test_sdk_identity_ignores_python_cache_directories(tmp_path, monkeypatch):
    monkeypatch.setattr(gate, "output", lambda *args: "")
    source = tmp_path / "components"
    source.mkdir()
    (source / "source.c").write_text("int x;")
    first = gate.sdk_identity(tmp_path)
    cache = source / "__pycache__"
    cache.mkdir()
    (cache / "temporary.pyc").write_bytes(b"cache")
    assert first == gate.sdk_identity(tmp_path)
    (source / "source.c").write_text("int y;")
    assert first != gate.sdk_identity(tmp_path)


def test_build_environment_ignores_launcher_bookkeeping():
    baseline = {"IDF_TARGET": "esp32s3", "BLOOMML_LOCAL_HTTP": "0", "CC": "cc"}
    noisy = baseline | {
        "IDF_GATE_BUILD_DIR": "build/idf-gate",
        "IDF_TOOLS_EXPORT_CMD": "temporary",
        "IDF_PYTHON_ENV_PATH": "/stable/python",
        "PATH": "/transient:/bin",
        "GROWBOX_FIRMWARE_GIT_SHA": "previous",
    }
    assert gate.build_environment(noisy) == baseline | {"IDF_PYTHON_ENV_PATH": "/stable/python"}
    assert gate.build_environment(baseline | {"BLOOMML_LOCAL_HTTP": "1"}) != baseline
