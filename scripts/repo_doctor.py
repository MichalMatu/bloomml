"""Read-only local toolchain diagnostics; never installs or touches hardware."""

import argparse
import json
import os
import re
import shutil
import subprocess
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def capture(args, root):
    try:
        proc = subprocess.run(
            args, cwd=root, capture_output=True, text=True, timeout=30, check=False
        )
        return proc.returncode, proc.stdout.strip()
    except (OSError, subprocess.TimeoutExpired):
        return None, ""


def locate(name, candidates=()):
    for item in candidates:
        if item and Path(item).is_file() and os.access(item, os.X_OK):
            return str(item)
    return shutil.which(name)


def classify(required, version, pattern=None):
    if version is None:
        return ("REQUIRED" if required else "OPTIONAL") + " / MISSING"
    if pattern and not re.search(pattern, version):
        return "INCOMPATIBLE"
    return ("REQUIRED" if required else "OPTIONAL") + " / AVAILABLE"


def diagnose(root, run=capture, which=locate):
    rows = []

    def add(name, status, detail=""):
        rows.append({"check": name, "status": status, "detail": detail})

    def version(name, executable, required=True, pattern=None, args=("--version",)):
        if not executable:
            add(name, classify(required, None))
            return
        rc, output = run([str(executable), *args], root)
        if rc != 0:
            add(name, "NOT CHECKED", "version command failed")
            return
        # Do not expose paths, environment or stderr; only first version line.
        value = output.splitlines()[0] if output else ""
        add(name, classify(required, value, pattern), value[:180])

    rc, head = run(["git", "rev-parse", "HEAD"], root)
    rc2, upstream = run(["git", "rev-parse", "origin/main"], root)
    rc3, branch = run(["git", "branch", "--show-current"], root)
    rc4, changes = run(["git", "status", "--porcelain", "--untracked-files=all"], root)
    add("source", "REQUIRED / AVAILABLE" if rc == 0 else "NOT CHECKED", head if rc == 0 else "")
    add(
        "upstream",
        "REQUIRED / AVAILABLE" if rc == rc2 == 0 and head == upstream else "INCOMPATIBLE",
        "HEAD matches origin/main" if rc == rc2 == 0 and head == upstream else "verify source",
    )
    add("branch", "REQUIRED / AVAILABLE" if rc3 == 0 else "NOT CHECKED", branch)
    add(
        "worktree",
        "REQUIRED / AVAILABLE" if rc4 == 0 else "NOT CHECKED",
        f"{len(changes.splitlines())} dirty entries; no cleanup or sync performed",
    )
    config = tomllib.loads((root / "pyproject.toml").read_text())
    spec = config["project"]["requires-python"]
    # This project currently pins a single minor. Refuse an unrecognized
    # declaration rather than guessing compatibility.
    match = re.fullmatch(r">=(\d+)\.(\d+),<(\d+)\.(\d+)", spec)
    python = root / ".venv/bin/python"
    pattern = None
    if match:
        major, minor, next_major, next_minor = map(int, match.groups())
        if major == next_major and next_minor == minor + 1:
            pattern = rf"\b{major}\.{minor}(?:\.|$)"
    if not pattern:
        add("Python contract", "NOT CHECKED", "unsupported requires-python expression")
    version("Python .venv", python if python.is_file() else None, pattern=pattern)
    if python.is_file():
        rc, _ = run([str(python), "-m", "pip", "check"], root)
        add(
            "Python dependencies",
            "REQUIRED / AVAILABLE"
            if rc == 0
            else ("INCOMPATIBLE" if rc is not None else "NOT CHECKED"),
            "pip check (output suppressed)",
        )
    else:
        add("Python dependencies", "NOT CHECKED", ".venv missing")
    version("CMake", which("cmake"))
    version("C++", which("c++"))
    version("Node.js (local)", which("node"))
    version("pnpm", which("pnpm"), pattern=r"^11\.10\.0(?:$|\s)")
    llvm = ("/opt/homebrew/opt/llvm/bin/", "/usr/local/opt/llvm/bin/", "/usr/bin/")
    version(
        "clang-tidy (host)",
        which("clang-tidy", (os.environ.get("CLANG_TIDY"), *(p + "clang-tidy" for p in llvm))),
    )
    # Formatting is owned by the pinned pre-commit hook, not a global binary.
    pc = root / ".venv/bin/pre-commit"
    version("pre-commit", pc if pc.is_file() else None)
    version(
        "clang-format (standalone)",
        which("clang-format", tuple(p + "clang-format" for p in llvm)),
        required=False,
    )
    add("clang-format hook", "NOT CHECKED", "pinned by .pre-commit-config.yaml; run check-fast")
    rc, idf = run(
        ["bash", "-c", "source scripts/source_idf.sh >/dev/null 2>&1 && idf.py --version"], root
    )
    add(
        "ESP-IDF",
        classify(True, idf if rc == 0 else None),
        idf.splitlines()[0][:180] if rc == 0 and idf else "",
    )
    for name in ("test/host/CMakeLists.txt", "test/lab", "tests", "web/pnpm-lock.yaml"):
        add(name, classify(True, "present" if (root / name).exists() else None))
    for name in (
        "build/host-tests",
        "build/host-lab",
        "build/idf-gate-production-http",
        "web/node_modules",
    ):
        add(
            name,
            classify(False, "present" if (root / name).exists() else None),
            "presence only; not a PASS receipt",
        )
    add("Kaggle", "NOT CHECKED", "optional; no network or credentials inspected")
    add("physical ESP32", "NOT CHECKED", "optional for offline; no hardware contact")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    rows = diagnose(ROOT)
    if args.json:
        print(json.dumps(rows, indent=2))
    else:
        for row in rows:
            print(f"{row['status']:22} {row['check']}: {row['detail']}")
    return int(any(row["status"] in {"REQUIRED / MISSING", "INCOMPATIBLE"} for row in rows))


if __name__ == "__main__":
    raise SystemExit(main())
