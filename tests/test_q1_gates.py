import os
import subprocess
from pathlib import Path

import pytest
from scripts.check_development_domains import violations

ROOT = Path(__file__).resolve().parents[1]


@pytest.mark.parametrize(
    ("path", "text"),
    [
        ("src/main.cpp", '#include "../tools/ml/model.h"'),
        ("web/src/app.ts", 'import x from "../../notebooks/run"'),
        ("components/a/CMakeLists.txt", 'add_subdirectory("../../test/lab")'),
    ],
)
def test_product_rejects_research_and_test_dependency(path, text):
    assert violations(path, text)


def test_allowed_dependencies():
    assert not violations("src/main.cpp", '#include "climate/ClimateContract.h"')
    assert not violations("web/src/a.test.ts", 'import x from "../../tests/fixture"')
    assert not violations("tools/ml/a.py", "import research")


@pytest.mark.parametrize("variable", ["SKIP_CLANG_TIDY", "SKIP_IDF_BUILD"])
def test_publication_skip_fails_before_running_gate(variable):
    result = subprocess.run(
        ["bash", "scripts/quality_gate_push.sh"],
        cwd=ROOT,
        env={**os.environ, variable: "1"},
        capture_output=True,
        text=True,
        timeout=10,
    )
    assert result.returncode == 2
    assert "publication gate refuses" in result.stderr


def test_unknown_scoped_gate_fails():
    result = subprocess.run(
        ["bash", "scripts/check_scoped.sh", "invented"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        timeout=10,
    )
    assert result.returncode == 2
