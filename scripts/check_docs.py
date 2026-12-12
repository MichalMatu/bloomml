"""Lightweight checks for live documentation; historical evidence is not a work order."""

import re
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
# Bound the live surface where documents intentionally retain historical receipts.
LIVE = {
    "AGENTS.md": None,
    "docs/README.md": None,
    "docs/ML_FIRST_CONTRACT.md": None,
    "docs/CURRENT_STATUS.md": "## 2026-12-10 — historical",
    "docs/PROJECT_ROADMAP.md": None,
    "docs/NEXT_CHAT.md": "## Historical",
    "docs/ARCHITECTURE.md": None,
    "docs/PROJECT_LAYOUT.md": None,
    "docs/TEST_LAB.md": "## 2026-12-10 — retained",
    "docs/CONFIGURATION_FLOW.md": None,
    "docs/PRODUCT_DIRECTION.md": None,
    "docs/simulator/RESEARCH_LAB.md": None,
}
LINK = re.compile(r"(?<!!)\[[^\]\n]+\]\(([^)\n]+)\)")
TARGET = re.compile(r"^([a-zA-Z0-9_.-]+):(?!=)", re.M)
MAKE = re.compile(r"(?<![\w/-])make\s+([a-z][a-z0-9_-]+)\b")
FENCE = re.compile(r"^\s*(?:\x60{3,}|~{3,})")
# Patterns are deliberately narrow: only explicit contradictory live declarations.
STALE = (
    r"Research publication pending",
    r"C3 not started",
    r"C3 NOT STARTED",
    r"C2 neutral compiler/migration NEXT",
    r"Next:\s*verify scoped research publication",
)
UNSAFE = (
    r"(?im)^\s*(?:[-*]\s*)?(?:\*\*)?Rule\s+(?:is\s+)?(?:disabled|not authoritative)",
    r"(?im)^\s*(?:[-*]\s*)?(?:\*\*)?ML\s+(?:is\s+)?(?:production approved|authoritative|active authority)",
    r"(?im)^\s*(?:[-*]\s*)?(?:\*\*)?IPO(?: activation)?\s+(?:is\s+)?(?:OPEN|ENABLED|ADMITTED)\b",
    r"(?im)^\s*(?:[-*]\s*)?(?:\*\*)?H[23]\s+(?:is\s+)?(?:PASS|ADMITTED)\b",
)


def live_text(text, stop):
    if stop and stop not in text:
        raise ValueError(f"missing historical boundary: {stop}")
    return text.split(stop, 1)[0] if stop else text


def prose(text):
    fenced = False
    for number, line in enumerate(text.splitlines(), 1):
        if FENCE.match(line):
            fenced = not fenced
            continue
        if not fenced:
            yield number, line


def check(root, live=LIVE):
    errors = []
    targets = set(TARGET.findall((root / "Makefile").read_text()))
    for name, stop in live.items():
        path = root / name
        if not path.is_file():
            errors.append(f"{name}: required live document missing")
            continue
        try:
            active = live_text(path.read_text(), stop)
        except ValueError as exc:
            errors.append(f"{name}: {exc}")
            continue
        lines = list(prose(active))
        for number, line in lines:
            for raw in LINK.findall(line):
                target = raw.strip().split(" ", 1)[0].strip("<>")
                uri = urlsplit(target)
                if uri.scheme or uri.netloc or not uri.path:
                    continue
                candidate = (path.parent / unquote(uri.path)).resolve()
                if not candidate.is_relative_to(root.resolve()) or not candidate.exists():
                    errors.append(f"{name}:{number}: broken local link {target}; fix target")
            # Only inline code explicitly claiming a make entrypoint. Examples
            # inside fences and historical excerpts are not parsed as live commands.
            for code in re.findall(r"\x60([^\x60\n]+)\x60", line):
                for target in MAKE.findall(code):
                    if target not in targets:
                        errors.append(
                            f"{name}:{number}: unknown make target {target}; use Makefile"
                        )
        body = "\n".join(line for _, line in lines)
        if name in {
            "docs/README.md",
            "docs/CURRENT_STATUS.md",
            "docs/PROJECT_ROADMAP.md",
            "docs/NEXT_CHAT.md",
            "docs/TEST_LAB.md",
        }:
            for pattern in STALE:
                if re.search(pattern, body):
                    errors.append(
                        f"{name}: stale active continuation ({pattern}); use CURRENT_STATUS"
                    )
        for pattern in UNSAFE:
            if re.search(pattern, body):
                errors.append(f"{name}: contradictory authority declaration; use ML_FIRST_CONTRACT")
    return errors


def main():
    errors = check(ROOT)
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print("DOCUMENTATION_GATE_PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
