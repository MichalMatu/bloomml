"""Verify an explicit local task checkpoint, without modifying Git or the worktree."""

import argparse
import hashlib
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def validate_scope(root, expected_head, protected, scope, actual_head, upstream, branch, entries):
    if actual_head != expected_head or upstream != expected_head or branch != "agent-work":
        raise ValueError("unexpected HEAD, upstream or managed worktree branch")
    if set(protected) & set(scope):
        raise ValueError("protected and task scopes overlap")
    expected = protected | scope
    actual = set()
    for entry in entries:
        if entry[:2] not in (b" M", b"??"):
            raise ValueError("staged, deleted, renamed or conflicted file")
        actual.add(entry[3:].decode())
    if actual != set(expected):
        raise ValueError("unexpected dirty path set; do not clean or stash")
    for path, checksum in expected.items():
        p = root / path
        if not p.resolve().is_relative_to(root.resolve()) or p.is_symlink() or not p.is_file():
            raise ValueError(f"invalid checkpoint path: {path}")
        if digest(p) != checksum:
            raise ValueError(f"checkpoint hash mismatch: {path}")
    return {"head": actual_head, "protected_verified": len(protected), "scope_verified": len(scope)}


def verify(root, baseline, checkpoint):
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=root)

    b = json.loads(baseline.read_text())
    c = json.loads(checkpoint.read_text())
    if c["head"] != b["head"]:
        raise ValueError("checkpoint belongs to a different source")
    return validate_scope(
        root,
        b["head"],
        b["protected_ux_sha256"],
        c["changed_sha256"],
        git("rev-parse", "HEAD").decode().strip(),
        git("rev-parse", "origin/main").decode().strip(),
        git("branch", "--show-current").decode().strip(),
        [
            e
            for e in git("status", "--porcelain=v1", "-z", "--untracked-files=all").split(b"\0")
            if e
        ],
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("checkpoint", type=Path)
    parser.add_argument("--baseline-sha256", required=True)
    parser.add_argument("--checkpoint-sha256", required=True)
    args = parser.parse_args()
    if (
        digest(args.baseline) != args.baseline_sha256
        or digest(args.checkpoint) != args.checkpoint_sha256
    ):
        parser.error("checkpoint receipt hash mismatch")
    try:
        result = verify(ROOT, args.baseline, args.checkpoint)
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
    print("TASK_SCOPE_GUARD_PASS " + json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
