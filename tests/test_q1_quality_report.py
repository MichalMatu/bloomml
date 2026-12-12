from copy import deepcopy

import pytest
from scripts.quality_report import REQUIRED, counts, verdict


def valid_report():
    stages = {}
    for name, kind in REQUIRED.items():
        stages[name] = {
            "status": "PASS",
            "kind": kind,
            "exit_code": 0,
            "seconds": 1.0,
            "log_sha256": "a" * 64,
            "counts": {"total": 2, "skipped": 0, "failed": 0, "executed_suites": 1},
        }
    return {"stages": stages}


def test_incomplete_report_is_not_pass():
    report = valid_report()
    assert verdict(report) == "PASS"
    for name in REQUIRED:
        bad = deepcopy(report)
        del bad["stages"][name]
        assert verdict(bad) == "BLOCKED"
    report["stages"]["pytest"]["counts"]["total"] = 0
    assert verdict(report) == "BLOCKED"


def test_skipped_and_failed_stages():
    report = valid_report()
    report["stages"]["frontend"]["status"] = "SKIP"
    assert verdict(report) != "PASS"
    report["stages"]["frontend"]["status"] = "FAIL"
    assert verdict(report) != "PASS"


def test_junit_rejects_empty_or_all_skipped(tmp_path):
    p = tmp_path / "pytest.xml"
    p.write_text("<testsuite/>")
    with pytest.raises(ValueError):
        counts("junit", "", tmp_path, "pytest")
    p.write_text("<testsuite><testcase><skipped/></testcase></testsuite>")
    with pytest.raises(ValueError):
        counts("junit", "", tmp_path, "pytest")
    p.write_text("<testsuite><testcase/><testcase><skipped/></testcase></testsuite>")
    assert counts("junit", "", tmp_path, "pytest") == {"total": 2, "failed": 0, "skipped": 1}


def test_frontend_and_display_require_actual_counts(tmp_path):
    assert (
        counts("frontend_tests", " Tests 207 passed (207)\n", tmp_path, "frontend")["total"] == 207
    )
    with pytest.raises(ValueError):
        counts("frontend_tests", "success", tmp_path, "frontend")
    line = "100% tests passed, 0 tests failed out of 1\n"
    assert counts("display_ctest", line * 8, tmp_path, "display")["total"] == 8
    with pytest.raises(ValueError):
        counts("display_ctest", line * 7, tmp_path, "display")
