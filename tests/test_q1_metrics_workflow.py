from pathlib import Path

import pytest
from scripts.task_scope_guard import digest, validate_scope


def test_scope_guard_accepts_only_exact_checkpoint(tmp_path):
    p = tmp_path / "docs.md"
    p.write_text("scope")
    u = tmp_path / "ux.ts"
    u.write_text("protected")
    protected = {"ux.ts": digest(u)}
    scope = {"docs.md": digest(p)}
    args = [
        tmp_path,
        "head",
        protected,
        scope,
        "head",
        "head",
        "agent-work",
        [b" M ux.ts", b"?? docs.md"],
    ]
    assert validate_scope(*args)["protected_verified"] == 1
    for index, value in [
        (4, "other"),
        (5, "other"),
        (6, "main"),
        (7, [b" M ux.ts"]),
        (7, [b"M  ux.ts", b"?? docs.md"]),
    ]:
        bad = args.copy()
        bad[index] = value
        with pytest.raises(ValueError):
            validate_scope(*bad)
    u.write_text("changed")
    with pytest.raises(ValueError, match="hash mismatch"):
        validate_scope(*args)


def test_metrics_counts_only_owned_sources(tmp_path, monkeypatch):
    # The script uses the same direct-script import convention as the existing gate.
    monkeypatch.syspath_prepend(str(Path(__file__).resolve().parents[1] / "scripts"))
    from repo_metrics import domain_metrics

    for name in (
        "src/main.cpp",
        "tools/ml/example.py",
        "src/generated/a.cpp",
        "tools/ml/final.py",
        "tests/test_a.py",
    ):
        p = tmp_path / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("one\ntwo\n")
    result = domain_metrics(
        tmp_path,
        [
            "src/main.cpp",
            "tools/ml/example.py",
            "src/generated/a.cpp",
            "tools/ml/final.py",
            "tests/test_a.py",
        ],
    )
    assert result["product"]["lines"] == 2
    assert result["research"]["files"] == 1
    assert result["test"]["files"] == 1
    assert result["tooling"]["files"] == 0
