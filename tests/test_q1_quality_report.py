from copy import deepcopy

import pytest
from scripts.quality_report import REQUIRED, counts, product_artifacts, verdict


def valid_report():
    stages = {}
    for name, kind in REQUIRED.items():
        stages[name] = {
            "status": "PASS",
            "kind": kind,
            "exit_code": 0,
            "seconds": 1.0,
            "log_sha256": "a" * 64,
            "counts": {"total": 2, "skipped": 0, "failed": 0},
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


def test_product_receipt_binds_current_image_and_partition(tmp_path):
    directory = tmp_path / "build/idf-gate-production-http"
    partition = directory / "partition_table/partition-table.bin"
    partition.parent.mkdir(parents=True)
    image = directory / "growbox_ml_controller.bin"
    sha = "a" * 40
    image.write_bytes(b"image:" + sha.encode())
    partition.write_bytes(b"partition")
    first = product_artifacts(tmp_path, sha)
    assert first["growbox_ml_controller.bin"]["bytes"] == len(image.read_bytes())
    partition.write_bytes(b"changed")
    assert product_artifacts(tmp_path, sha) != first
    with pytest.raises(ValueError):
        product_artifacts(tmp_path, "b" * 40)
    partition.unlink()
    with pytest.raises(OSError):
        product_artifacts(tmp_path, sha)


def test_install_receipt_rejects_dirty_or_mismatched_source(monkeypatch, tmp_path):
    import scripts.quality_report as quality

    source = {"sha": "a" * 40, "fingerprint": "b" * 64, "dirty": False}
    artifacts = {"image": {"bytes": 1, "sha256": "c" * 64}}
    report = valid_report()
    report.update(
        decision="PASS",
        source=source.copy(),
        source_after=source.copy(),
        product_artifacts=artifacts,
    )
    monkeypatch.setattr(quality, "identity", lambda: source)
    monkeypatch.setattr(quality, "product_artifacts", lambda *_: artifacts)
    quality.save(tmp_path, report)
    assert quality.verify_product(tmp_path) == source["sha"]
    source["dirty"] = True
    with pytest.raises(ValueError):
        quality.verify_product(tmp_path)
    source["dirty"] = False
    source["sha"] = "d" * 40
    with pytest.raises(ValueError):
        quality.verify_product(tmp_path)
    source["sha"] = "a" * 40
    monkeypatch.setattr(quality, "product_artifacts", lambda *_: {})
    with pytest.raises(ValueError):
        quality.verify_product(tmp_path)
