import shutil

import pytest
from scripts.test_lab_index import ROOT, ctest_registration, exact, index, validate_collection


@pytest.mark.parametrize(
    "actual,expected",
    [([], []), ([], ["a"]), (["a", "a"], ["a"]), (["a"], ["a", "a"]), (["a", "b"], ["a"])],
)
def test_bad_registration(actual, expected):
    with pytest.raises(ValueError):
        exact(actual, expected)


def test_current_static_index():
    result = index(ROOT)
    assert result["status"] == "STATIC_INDEX_ONLY"
    assert all(result["ctest_groups"].values())


def test_collection_checks():
    paths = ["tests/test_test_lab_replay.py"]
    node = paths[0] + "::test_example"
    assert validate_collection(node, paths) == [node]
    for output in ("", node + "\n" + node, "tests/test_wrong.py::test_other"):
        with pytest.raises(ValueError):
            validate_collection(output, paths)


def test_real_ctest_registration(tmp_path):
    cmake = shutil.which("cmake")
    assert cmake
    f = tmp_path / "CTestTestfile.cmake"
    f.write_text(f'add_test(probe "{cmake}" -E true)\n')
    assert ctest_registration(tmp_path, "^probe$", ["probe"]) == ["probe"]
    with pytest.raises(ValueError):
        ctest_registration(tmp_path, "^wrong$", ["probe"])
    f.write_text(
        f'add_test(probe "{cmake}" -E true)\nset_tests_properties(probe PROPERTIES DISABLED TRUE)\n'
    )
    with pytest.raises(ValueError, match="disabled"):
        ctest_registration(tmp_path, "^probe$", ["probe"])
