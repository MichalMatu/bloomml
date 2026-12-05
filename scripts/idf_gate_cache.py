"""Reuse only compatible, repository-owned ESP-IDF gate builds."""

import fcntl
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CANONICAL = {"idf-gate", "idf-gate-v6-fake"}


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def output(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def checked_paths(raw, raw_sdk):
    base = ROOT / "build"
    directory = ROOT / raw
    sdk = ROOT / raw_sdk
    # Reject aliases and traversal before any destructive operation.
    if (
        base.is_symlink()
        or directory.is_symlink()
        or directory.parent != base
        or not directory.name.startswith("idf-gate")
        or directory.resolve() != directory
        or sdk != directory / "sdkconfig"
        or sdk.is_symlink()
    ):
        raise ValueError(
            "IDF gate requires a direct, non-symlink build/idf-gate* directory and its own sdkconfig"
        )
    return directory, sdk


def fingerprint(defaults, profile, mode):
    paths = output("git", "ls-files", "-z").split("\0")
    config = [
        name
        for name in paths
        if name
        and (
            name.startswith("config/")
            or Path(name).name in {"CMakeLists.txt", "idf_component.yml", "dependencies.lock"}
            or Path(name).suffix == ".cmake"
            or Path(name).name.startswith("Kconfig")
        )
    ]
    config = sorted(set(config + defaults.split(";")))
    inputs = {name: digest(ROOT / name) for name in config if (ROOT / name).is_file()}
    for name in defaults.split(";"):
        if not (ROOT / name).is_file():
            raise ValueError("Missing SDK defaults: " + name)
    env = {
        k: v
        for k, v in os.environ.items()
        if k.startswith(("BLOOMML_", "GROWBOX_", "IDF_", "ESP_IDF_", "CMAKE_"))
        or k in {"CC", "CXX", "CFLAGS", "CXXFLAGS", "PATH"}
    }
    tools = {}
    for tool in ("idf.py", "cmake", "ninja", "xtensa-esp32s3-elf-gcc"):
        path = shutil.which(tool)
        if path:
            tools[tool] = [str(Path(path).resolve()), output(tool, "--version")]
    idf_root = Path(os.environ["IDF_PATH"]).resolve()
    idf_revision = output("git", "-C", str(idf_root), "rev-parse", "HEAD")
    # A locally modified SDK is not a trusted reusable toolchain.
    if output("git", "-C", str(idf_root), "status", "--porcelain", "--untracked-files=no"):
        raise ValueError("ESP-IDF tracked files are modified; gate cache identity is uncertain")
    key = [
        profile,
        mode,
        defaults,
        inputs,
        env,
        tools,
        str(idf_root),
        idf_revision,
        sys.executable,
        sys.version,
    ]
    return hashlib.sha256(json.dumps(key, sort_keys=True).encode()).hexdigest()


def cache_state(directory, sdk, key):
    cache = directory / "CMakeCache.txt"
    if not cache.is_file() or cache.is_symlink() or not sdk.is_file() or sdk.is_symlink():
        return None
    return {"key": key, "cache": digest(cache), "sdk": digest(sdk)}


def main():
    raw, defaults, raw_sdk, profile, mode = sys.argv[1:]
    directory, sdk = checked_paths(raw, raw_sdk)
    directory.parent.mkdir(exist_ok=True)
    lock = directory.parent / ("." + directory.name + ".lock")
    fd = os.open(lock, os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, "w") as handle:
        fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
        key = fingerprint(defaults, profile, mode)
        stamp = directory / ".gate-cache.json"
        if stamp.is_symlink():
            raise ValueError("Refusing symlinked gate cache receipt")
        try:
            previous = json.loads(stamp.read_text())
        except (FileNotFoundError, ValueError):
            previous = None
        current = cache_state(directory, sdk, key)
        if current is not None and current == previous:
            print("IDF_GATE_CACHE_HIT", directory.name, flush=True)
        elif directory.exists() and any(directory.iterdir()):
            cache = directory / "CMakeCache.txt"
            owner = "CMAKE_HOME_DIRECTORY:INTERNAL=" + str(ROOT)
            # Never clean custom/hardware/evidence directories or an unknown tree.
            if (
                directory.name not in CANONICAL
                or cache.is_symlink()
                or not cache.is_file()
                or owner not in cache.read_text().splitlines()
            ):
                raise ValueError(
                    "Unverified or incompatible gate directory; refusing automatic cleanup: "
                    + str(directory)
                )
            print("IDF_GATE_CACHE_INVALIDATE", directory.name, flush=True)
            run("idf.py", "-B", str(directory), "fullclean")
            if sdk.is_file():
                sdk.unlink()
        else:
            print("IDF_GATE_CACHE_COLD", directory.name, flush=True)
        directory.mkdir(exist_ok=True)
        stamp.unlink(missing_ok=True)
        args = [
            "idf.py",
            "-B",
            str(directory),
            "-D",
            "SDKCONFIG=" + str(sdk),
            "-D",
            "SDKCONFIG_DEFAULTS=" + defaults,
            "-D",
            "GROWBOX_FIRMWARE_GIT_SHA=" + output("git", "rev-parse", "HEAD"),
        ]
        if profile:
            args += ["-D", "GROWBOX_BOARD_PROFILE=" + profile]
        if mode:
            args += ["-D", "GROWBOX_APP_MODE=" + mode]
        run(*args, "build")
        state = cache_state(directory, sdk, key)
        if state is None:
            raise ValueError("Successful build lacks expected cache metadata")
        stamp.write_text(json.dumps(state, sort_keys=True) + "\n")


if __name__ == "__main__":
    main()
