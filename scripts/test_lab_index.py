"""Derived test inventory and fail-closed registration checks."""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GROUPS = ("LAB_HOST_TARGETS", "LAB_STAGE13_TARGETS", "LAB_NATIVE_TARGETS")
PY_SUITES = (
    "tests/test_test_lab_replay.py",
    "tests/test_native_admin_assets.py",
    "tests/test_native_bootstrap.py",
    "tests/test_native_status_schema.py",
)


def exact(actual, expected):
    if not expected or len(set(expected)) != len(expected):
        raise ValueError("empty or duplicate expected registration")
    if len(set(actual)) != len(actual) or sorted(actual) != sorted(expected):
        raise ValueError(f"registration mismatch: actual={actual}, expected={expected}")


def ctest_registration(directory, regex, expected):
    result = subprocess.run(
        ["ctest", "--test-dir", str(directory), "-R", regex, "--show-only=json-v1"],
        check=True,
        capture_output=True,
        text=True,
    )
    tests = json.loads(result.stdout)["tests"]
    names = [entry["name"] for entry in tests]
    exact(names, expected)
    for entry in tests:
        properties = {p["name"]: p["value"] for p in entry.get("properties", [])}
        if str(properties.get("DISABLED", False)).lower() in {"true", "1", "on"}:
            raise ValueError(f"disabled registration: {entry['name']}")
        if not entry.get("command"):
            raise ValueError(f"missing executable command: {entry['name']}")
    return names


def index(root):
    make = (root / "Makefile").read_text()
    groups = {}
    for group in GROUPS:
        matches = re.findall(rf"^{group}\s*:=\s*([^\n]+)$", make, re.M)
        if len(matches) != 1:
            raise ValueError(f"missing/ambiguous group {group}")
        groups[group] = matches[0].split()
        exact(groups[group], groups[group])
    source = (root / "test/host/CMakeLists.txt").read_text()
    registered = re.findall(r"\badd_test\s*\(\s*NAME\s+([\w-]+)", source)
    for name in set().union(*map(set, groups.values())):
        if registered.count(name) != 1:
            raise ValueError(f"missing/duplicate static CTest declaration: {name}")
    for path in PY_SUITES:
        if not (root / path).is_file() or path not in make:
            raise ValueError(f"missing Python suite {path}")
    classes = [
        ("unit/integration/contracts", "Product/Test Lab", "make test-host", "host", "CTest"),
        (
            "Python unit/integration",
            "Quality/Research/Test Lab",
            "python -m pytest -m 'not hardware'",
            "host",
            "pytest",
        ),
        (
            "virtual HIL/fault/safety/replay",
            "Test Lab",
            "make test-lab",
            "host+cJSON",
            "CTest/pytest",
        ),
        (
            "real-model inference/parity",
            "Research/Test Lab",
            "make test-lab-stage13",
            "host+cJSON+fixture",
            "CTest",
        ),
        (
            "native API/network/crypto",
            "Product/Test Lab",
            "make test-lab-native-admin",
            "host+cJSON+mbedTLS",
            "CTest/pytest",
        ),
        ("frontend", "Product", "pnpm --dir web gate", "web", "Vitest"),
        ("firmware compilation/static", "Quality", "make check-push", "SDK+host", "Quality Report"),
        (
            "simulation/research",
            "Research Lab",
            "explicit research test paths",
            "offline host",
            "experiment manifest",
        ),
        (
            "physical HIL/E2E",
            "Test Lab/operator",
            "make test-board",
            "authorized hardware",
            "separate hardware receipt",
        ),
    ]
    return {
        "schema": "bloomml-test-lab-index-v1",
        "status": "STATIC_INDEX_ONLY",
        "ctest_groups": groups,
        "python_lab_suites": PY_SUITES,
        "classes": [
            dict(zip(("class", "owner", "entrypoint", "environment", "evidence"), row, strict=True))
            for row in classes
        ],
    }


def validate_collection(output, paths):
    nodes = [
        line.strip() for line in output.splitlines() if "::" in line and line.startswith("tests/")
    ]
    if not nodes or len(set(nodes)) != len(nodes):
        raise ValueError("empty or duplicate pytest collection")
    exact(sorted({n.split("::", 1)[0] for n in nodes}), sorted(paths))
    return nodes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("index")
    ct = sub.add_parser("ctest")
    ct.add_argument("directory", type=Path)
    ct.add_argument("regex")
    ct.add_argument("names", nargs="+")
    py = sub.add_parser("pytest")
    py.add_argument("paths", nargs="+")
    args = parser.parse_args()
    try:
        if args.action == "index":
            print(json.dumps(index(ROOT), indent=2))
        elif args.action == "ctest":
            names = ctest_registration(args.directory, args.regex, args.names)
            print(f"CTEST_REGISTRATION_PASS {len(names)} (not execution)")
        else:
            if any(p not in PY_SUITES for p in args.paths):
                raise ValueError("only explicit offline lab suites")
            proc = subprocess.run(
                [
                    sys.executable,
                    "-m",
                    "pytest",
                    "--collect-only",
                    "-q",
                    "-m",
                    "not hardware",
                    *args.paths,
                ],
                cwd=ROOT,
                check=True,
                capture_output=True,
                text=True,
            )
            print(
                f"PYTEST_COLLECTION_PASS {len(validate_collection(proc.stdout, args.paths))} (not execution)"
            )
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as exc:
        print(f"TEST_LAB_REGISTRATION_FAIL: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
