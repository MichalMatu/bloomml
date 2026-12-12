"""Read-only baseline for source metrics and tooling availability, no tests or builds."""

import importlib.metadata
import json
import shutil
import subprocess
from pathlib import Path

from quality_report import identity

ROOT = Path(__file__).resolve().parents[1]
DOMAINS = {
    "product": ("src/", "lib/", "components/", "web/src/"),
    "research": ("tools/ml/", "notebooks/"),
    "test": ("test/", "tests/"),
    "tooling": ("scripts/", "tools/sandbox/"),
}
EXTENSIONS = {".c", ".cc", ".cpp", ".h", ".hpp", ".py", ".ts", ".tsx", ".js", ".jsx"}


def domain_metrics(root, paths):
    results = {name: {"files": 0, "lines": 0, "largest": []} for name in DOMAINS}
    for path in sorted(set(paths)):
        p = Path(path)
        if p.suffix not in EXTENSIONS or any(
            x in {"third_party", "vendor", "generated"} for x in p.parts
        ):
            continue
        if "final" in p.stem.lower() or "final" in p.parts:
            continue
        domain = next(
            (name for name, prefixes in DOMAINS.items() if path.startswith(prefixes)), None
        )
        if not domain or not (root / path).is_file() or (root / path).is_symlink():
            continue
        lines = len((root / path).read_bytes().splitlines())
        row = results[domain]
        row["files"] += 1
        row["lines"] += lines
        row["largest"].append({"path": path, "lines": lines})
    for row in results.values():
        row["largest"] = sorted(row["largest"], key=lambda item: (-item["lines"], item["path"]))[:5]
    return results


def package(name):
    try:
        return {"status": "AVAILABLE", "version": importlib.metadata.version(name)}
    except importlib.metadata.PackageNotFoundError:
        return {"status": "NOT_CHECKED", "reason": "optional tool not installed"}


def baseline():
    paths = (
        subprocess.check_output(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT)
        .decode()
        .split("\0")
    )
    result = {
        "schema": "bloomml-q1-metrics-v1",
        "source": identity(),
        "scope": "READ_ONLY_BASELINE",
        "domains": domain_metrics(ROOT, paths),
        "coverage": {
            "python": {"tool": package("coverage"), "status": "NOT_MEASURED"},
            "cpp": {
                "llvm_cov_available": bool(shutil.which("llvm-cov")),
                "gcov_available": bool(shutil.which("gcov")),
                "status": "NOT_MEASURED",
            },
            "frontend": {
                "provider_installed": any(
                    (ROOT / "web/node_modules/@vitest" / name).exists()
                    for name in ("coverage-v8", "coverage-istanbul")
                ),
                "status": "NOT_MEASURED",
            },
        },
        "static": {
            "architecture": "make check-fast",
            "frontend_cycles": "existing module-boundaries test",
            "python_lint": "existing Ruff hook",
            "cpp_static": "existing host clang-tidy",
            "dead_code": "NOT_EVALUATED",
        },
        "firmware": {
            "flash_sections": "NOT_MEASURED",
            "internal_ram": "NOT_MEASURED",
            "psram": "NOT_MEASURED",
            "stack": "NOT_MEASURED",
            "timing": "NOT_MEASURED",
            "hardware": "BLOCKED_OUT_OF_SCOPE",
        },
        "notes": "Counts are source lines, not coverage or complexity. Generated/vendor code excluded; no runtime or hardware qualification.",
    }
    return result


if __name__ == "__main__":
    print(json.dumps(baseline(), indent=2, sort_keys=True))
