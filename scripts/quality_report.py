"""Record actual execution of the existing publication gate; not a qualification registry."""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import time
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REQUIRED = {
    "architecture": "check",
    "documentation": "check",
    "frontend": "frontend_tests",
    "pytest": "junit",
    "host_configure": "build",
    "host_build": "build",
    "host_ctest": "junit",
    "display": "display_ctest",
    "clang_tidy": "check",
    "idf_production_http": "build",
}
ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def identity():
    state = hashlib.sha256()
    sha = git("rev-parse", "HEAD").decode().strip()
    state.update(sha.encode())
    state.update(git("diff", "HEAD", "--binary", "--no-ext-diff"))
    # Include untracked source, not ignored caches. Never print their content.
    for raw in sorted(git("ls-files", "--others", "--exclude-standard", "-z").split(b"\0")):
        if not raw:
            continue
        p = ROOT / os.fsdecode(raw)
        state.update(raw + b"\0")
        state.update(
            os.fsencode(os.readlink(p))
            if p.is_symlink()
            else hashlib.sha256(p.read_bytes()).digest()
        )
    return {
        "sha": sha,
        "fingerprint": state.hexdigest(),
        "dirty": bool(git("status", "--porcelain")),
    }


def save(directory, report):
    tmp = directory / "report.tmp"
    tmp.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    tmp.replace(directory / "report.json")


def load(directory):
    return json.loads((directory / "report.json").read_text())


def counts(kind, output, directory, name):
    """Fail closed if a test stage exits zero without interpretable nonempty evidence."""
    clean = ANSI.sub("", output)
    if kind == "junit":
        p = directory / (name + ".xml")
        cases = ET.parse(p).getroot().findall(".//testcase")
        result = {
            "total": len(cases),
            "skipped": sum(c.find("skipped") is not None for c in cases),
            "failed": sum(
                c.find("failure") is not None or c.find("error") is not None for c in cases
            ),
        }
    elif kind == "frontend_tests":
        matches = re.findall(r"^\s*Tests\s+([^\n]+)", clean, re.M)
        if len(matches) != 1:
            raise ValueError("expected exactly one Vitest summary")
        line = matches[0]
        passed = re.search(r"(\d+)\s+passed", line)
        total = re.search(r"\((\d+)\)", line)
        if not passed or not total:
            raise ValueError("missing Vitest counts")
        result = {"total": int(total[1]), "skipped": int(total[1]) - int(passed[1]), "failed": 0}
    elif kind == "display_ctest":
        summaries = re.findall(r"\d+% tests passed,\s*(\d+) tests failed out of (\d+)", clean)
        if len(summaries) != 8 or any(int(total) == 0 for _, total in summaries):
            raise ValueError("expected nonempty results for all eight display/Clay suites")
        result = {
            "total": sum(int(total) for _, total in summaries),
            "failed": sum(int(f) for f, _ in summaries),
            "skipped": 0,
        }
    else:
        return None
    if result["total"] <= result["skipped"] or result["failed"] or result["skipped"] < 0:
        raise ValueError("no passing executed tests or failed tests")
    return result


def verdict(report):
    stages = report["stages"]
    if set(stages) != set(REQUIRED):
        return "BLOCKED"
    for name, kind in REQUIRED.items():
        row = stages[name]
        if row.get("status") != "PASS" or row.get("kind") != kind or row.get("exit_code") != 0:
            return "FAIL" if row.get("status") == "FAIL" else "BLOCKED"
        if kind in {"junit", "frontend_tests", "display_ctest"}:
            c = row.get("counts") or {}
            if (
                not isinstance(c.get("total"), int)
                or c["total"] <= c.get("skipped", c["total"])
                or c.get("failed") != 0
            ):
                return "BLOCKED"
        if (
            not isinstance(row.get("seconds"), int | float)
            or row["seconds"] < 0
            or not row.get("log_sha256")
        ):
            return "BLOCKED"
    return "PASS"


def begin():
    directory = ROOT / "build" / ("quality-" + uuid.uuid4().hex)
    directory.mkdir(parents=True)
    versions = {"python": sys.version.split()[0]}
    for tool in ("git", "cmake", "c++", "node", "pnpm"):
        try:
            proc = subprocess.run([tool, "--version"], capture_output=True, text=True, timeout=10)
            versions[tool] = (
                proc.stdout.splitlines()[0]
                if proc.returncode == 0 and proc.stdout
                else "NOT_CHECKED"
            )
        except (OSError, subprocess.TimeoutExpired):
            versions[tool] = "NOT_CHECKED"
    report = {
        "schema": "bloomml-quality-v1",
        "run_id": directory.name,
        "source": identity(),
        "scope": "FULL_PUBLICATION_SOFTWARE",
        "tool_versions": versions,
        "config": {"HOST_BUILD_JOBS": os.environ.get("HOST_BUILD_JOBS", "2")},
        "stages": {},
        "decision": "BLOCKED",
        "hardware_qualification": "NOT_APPLICABLE",
        "ml_qualification": "NOT_APPLICABLE",
        "production_admission": "NOT_GRANTED",
    }
    report["input_sha256"] = {
        name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        for name in (
            "pyproject.toml",
            "requirements-lock.txt",
            "requirements-dev.txt",
            "web/package.json",
            "web/pnpm-lock.yaml",
            "web/pnpm-workspace.yaml",
            ".pre-commit-config.yaml",
            "scripts/quality_gate_push.sh",
        )
    }
    save(directory, report)
    print(directory)


def step(directory, name, command):
    report = load(directory)
    if name not in REQUIRED or name in report["stages"] or not command:
        raise ValueError("unexpected/duplicate stage or missing command")
    kind = REQUIRED[name]
    if kind == "junit":
        flag = "--junitxml=" if name == "pytest" else "--output-junit="
        command = [*command, flag + str(directory / (name + ".xml"))]
    log = directory / (name + ".log")
    start = time.monotonic()
    code = 1
    reason = ""
    with log.open("wb") as stream:
        try:
            with subprocess.Popen(
                command, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
            ) as proc:
                for line in iter(proc.stdout.readline, b""):
                    stream.write(line)
                    sys.stdout.buffer.write(line)
                    sys.stdout.buffer.flush()
                code = proc.wait()
        except OSError as exc:
            reason = type(exc).__name__
    data = log.read_bytes()
    observed = None
    if code == 0:
        try:
            observed = counts(kind, data.decode(errors="replace"), directory, name)
        except (ValueError, OSError, ET.ParseError) as exc:
            reason = str(exc)
            code = 1
    row = {
        "kind": kind,
        "status": "PASS" if code == 0 else "FAIL",
        "exit_code": code,
        "seconds": round(time.monotonic() - start, 3),
        "counts": observed,
        "reason": reason or ("" if code == 0 else "command failed"),
        "log": log.name,
        "log_sha256": hashlib.sha256(data).hexdigest(),
    }
    xml = directory / (name + ".xml")
    if xml.is_file():
        row["junit_sha256"] = hashlib.sha256(xml.read_bytes()).hexdigest()
    report["stages"][name] = row
    save(directory, report)
    return code


def product_artifacts(root, sha):
    directory = root / "build/idf-gate-production-http"
    paths = ("growbox_ml_controller.bin", "partition_table/partition-table.bin")
    result = {}
    for name in paths:
        data = (directory / name).read_bytes()
        if not data or (name == paths[0] and sha.encode() not in data):
            raise ValueError("missing or stale product artifact: " + name)
        result[name] = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    return result


def finish(directory, exit_code):
    report = load(directory)
    for name, kind in REQUIRED.items():
        if name not in report["stages"]:
            report["stages"][name] = {"kind": kind, "status": "BLOCKED", "reason": "not executed"}
    report["source_after"] = identity()
    decision = verdict(report)
    if report["source_after"] != report["source"]:
        decision = "BLOCKED"
        report["reason"] = "source changed during gate"
    elif report["source"]["dirty"]:
        decision = "BLOCKED"
        report["reason"] = "dirty source is not exact publication evidence"
    elif exit_code != 0 and decision == "PASS":
        decision = "FAIL"
    if decision == "PASS":
        try:
            report["product_artifacts"] = product_artifacts(ROOT, report["source"]["sha"])
        except (OSError, ValueError) as exc:
            decision = "BLOCKED"
            report["reason"] = str(exc)
    report["decision"] = decision
    save(directory, report)
    print(f"QUALITY_REPORT {decision}: {directory / 'report.json'}", flush=True)
    return int(decision != "PASS")


def verify_product(directory):
    report = load(directory)
    source = identity()
    if (
        source["dirty"]
        or report.get("decision") != "PASS"
        or report.get("source") != source
        or report.get("source_after") != source
        or verdict(report) != "PASS"
        or report.get("product_artifacts") != product_artifacts(ROOT, source["sha"])
    ):
        raise ValueError("current clean source and product artifacts require matching PASS receipt")
    return source["sha"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("begin")
    stage = sub.add_parser("step")
    stage.add_argument("directory", type=Path)
    stage.add_argument("name")
    stage.add_argument("command", nargs=argparse.REMAINDER)
    verify = sub.add_parser("verify-product")
    verify.add_argument("directory", type=Path)
    end = sub.add_parser("finish")
    end.add_argument("directory", type=Path)
    end.add_argument("exit_code", type=int)
    args = parser.parse_args()
    if args.action == "begin":
        begin()
        return 0
    if args.action == "step":
        return step(args.directory, args.name, args.command)
    if args.action == "verify-product":
        print(verify_product(args.directory))
        return 0
    return finish(args.directory, args.exit_code)


if __name__ == "__main__":
    raise SystemExit(main())
