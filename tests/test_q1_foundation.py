from scripts.check_docs import check
from scripts.repo_doctor import classify


def test_docs_positive_and_negative(tmp_path):
    (tmp_path / "Makefile").write_text("check-fast:\n\ttrue\n")
    (tmp_path / "docs").mkdir()
    (tmp_path / "docs/ok.md").write_text("# OK\n")
    page = tmp_path / "docs/README.md"
    live = {"docs/README.md": "## Historical"}
    page.write_text("[ok](ok.md) \x60make check-fast\x60\n## Historical\n[old](gone.md)\n")
    assert check(tmp_path, live) == []
    page.write_text(
        "[broken](gone.md) \x60make invented\x60\nC3 NOT STARTED\nML authoritative\n## Historical\n"
    )
    errors = check(tmp_path, live)
    assert any("broken local link" in e for e in errors)
    assert any("unknown make target" in e for e in errors)
    assert any("stale active continuation" in e for e in errors)
    assert any("contradictory authority" in e for e in errors)


def test_missing_historical_boundary(tmp_path):
    (tmp_path / "Makefile").write_text("check:\n")
    (tmp_path / "page.md").write_text("No boundary\n")
    assert "missing historical boundary" in check(tmp_path, {"page.md": "## Historical"})[0]


def test_doctor_statuses():
    assert classify(True, None) == "REQUIRED / MISSING"
    assert classify(False, None) == "OPTIONAL / MISSING"
    assert classify(True, "Python 3.13.9", r"3\.11\.") == "INCOMPATIBLE"
    assert classify(True, "Python 3.11.9", r"3\.11\.") == "REQUIRED / AVAILABLE"
    assert classify(False, "available") == "OPTIONAL / AVAILABLE"
