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


def sdk_identity(idf_root):
    """Support git checkouts and installed SDK trees without repository metadata."""
    env = os.environ.copy()
    # Hooks may inherit GIT_DIR/GIT_WORK_TREE from the project repository.
    local_vars = output("git", "rev-parse", "--local-env-vars").splitlines()
    for name in local_vars:
        env.pop(name, None)
    if (idf_root / ".git").exists():
        git = ["git", "-C", str(idf_root)]
        revision = subprocess.check_output(git + ["rev-parse", "HEAD"], env=env, text=True).strip()
        dirty = subprocess.check_output(
            git + ["status", "--porcelain", "--untracked-files=normal"], env=env, text=True
        ).strip()
        if not dirty:
            return ["git", revision]
    # ESP-IDF also supports unpacked SDK installations. Fingerprint the installed
    # source tree (file identities, metadata and link targets), not the project Git.
    # This avoids re-reading every source byte on each warm gate.
    state = hashlib.sha256()
    for path, dirs, files in os.walk(idf_root, followlinks=False):
        dirs[:] = sorted(d for d in dirs if d != ".git" and d != "__pycache__")
        names = files + [name for name in dirs if (Path(path) / name).is_symlink()]
        for name in sorted(names):
            if name == ".git" or name.endswith(".pyc"):
                continue
            p = Path(path) / name
            st = p.lstat()
            entry = [
                str(p.relative_to(idf_root)),
                st.st_mode,
                st.st_size,
                st.st_mtime_ns,
                st.st_ctime_ns,
                os.readlink(p) if p.is_symlink() else "",
            ]
            state.update(json.dumps(entry).encode() + b"\n")
    for name in ("tools/cmake/version.cmake", "tools/cmake/project.cmake", "tools/idf.py"):
        p = idf_root / name
        if p.is_file():
            state.update(digest(p).encode())
    return ["installed-tree", state.hexdigest()]


def build_environment(environ):
    # Explicit launcher arguments identify the gate. Ignore transient SDK
    # activation bookkeeping; actual executable identities are checked below.
    return {
        k: v
        for k, v in environ.items()
        if (
            k.startswith(("BLOOMML_", "GROWBOX_", "CMAKE_"))
            or k
            in {
                "IDF_TARGET",
                "IDF_PATH",
                "IDF_TOOLS_PATH",
                "IDF_PYTHON_ENV_PATH",
                "IDF_COMPONENT_MANAGER",
                "IDF_EXTRA_ACTIONS_PATH",
                "IDF_CCACHE_ENABLE",
                "CC",
                "CXX",
                "CFLAGS",
                "CXXFLAGS",
                "CPPFLAGS",
                "LDFLAGS",
                "AR",
                "AS",
                "LD",
                "RANLIB",
                "NM",
                "STRIP",
                "PYTHONPATH",
                "CPATH",
                "C_INCLUDE_PATH",
                "CPLUS_INCLUDE_PATH",
                "LIBRARY_PATH",
                "PKG_CONFIG_PATH",
                "SDKROOT",
            }
        )
        and k != "GROWBOX_FIRMWARE_GIT_SHA"
    }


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
    env = build_environment(os.environ)
    tools = {}
    for tool in ("idf.py", "cmake", "ninja", "xtensa-esp32s3-elf-gcc"):
        path = shutil.which(tool)
        if path:
            resolved = Path(path).resolve()
            st = resolved.stat()
            tools[tool] = [str(resolved), st.st_size, st.st_mtime_ns, output(tool, "--version")]
    idf_root = Path(os.environ["IDF_PATH"]).resolve()
    idf_revision = sdk_identity(idf_root)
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
        state = cache_state(directory, sdk, fingerprint(defaults, profile, mode))
        if state is None:
            raise ValueError("Successful build lacks expected cache metadata")
        stamp.write_text(json.dumps(state, sort_keys=True) + "\n")


if __name__ == "__main__":
    raise SystemExit(
        "Historical cache tool; use scripts/build_product.sh. Retained for host regression tests."
    )
