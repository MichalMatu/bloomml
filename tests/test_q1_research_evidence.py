from copy import deepcopy

import pytest

from tools.ml.research_evidence import audit_experiment_manifest, audit_model_evidence


def experiment():
    return {
        "schema": "bloomml-research-experiment-v1",
        "source_commit": "a" * 40,
        "config_sha256": "b" * 64,
        "contract_hash": "c" * 64,
        "dataset_manifest_sha256": "d" * 64,
        "experiment_id": "synthetic-unit-probe",
        "hypothesis": "test metadata only",
        "methodology": "C3A_METHODOLOGY.md",
        "data_domain": "synthetic",
        "limitations": "no measured hardware",
        "baseline_ids": ["Rule"],
        "metric_ids": ["tracking"],
        "acceptance_refs": ["existing DEV contract"],
        "dependency_hashes": {"lock": "e" * 64},
        "final": {"run": False, "seeds": None},
        "groups": [
            {"group_id": "a", "parameter_family_sha256": "1" * 64, "split": "train", "seeds": [1]},
            {"group_id": "b", "parameter_family_sha256": "2" * 64, "split": "dev", "seeds": [2]},
        ],
    }


def test_experiment_metadata_only():
    result = audit_experiment_manifest(experiment())
    assert result["qualification"] == "NOT_EVALUATED"
    assert result["final"] == "SEALED"


@pytest.mark.parametrize(
    "case", ["final", "family", "seed", "duplicate_group", "missing_hash", "missing_baseline"]
)
def test_experiment_rejects_bad_metadata(case):
    m = experiment()
    if case == "final":
        m["final"]["run"] = True
    elif case == "family":
        m["groups"][1]["parameter_family_sha256"] = m["groups"][0]["parameter_family_sha256"]
    elif case == "seed":
        m["groups"][1]["seeds"] = [1]
    elif case == "duplicate_group":
        m["groups"][1]["group_id"] = "a"
    elif case == "missing_hash":
        del m["contract_hash"]
    else:
        m["baseline_ids"] = []
    with pytest.raises(ValueError):
        audit_experiment_manifest(m)


def model():
    return {
        "schema": "bloomml-model-evidence-v1",
        "candidate_id": "unit-probe",
        "model_family": "Ridge",
        "methodology": "C3A_METHODOLOGY.md",
        "limitations": "host only",
        "source_commit": "a" * 40,
        "contract_hash": "b" * 64,
        "artifact_hashes": {"weights": "c" * 64},
        "dependency_hashes": {"lock": "d" * 64},
        "qualification": "HOLD",
        "runtime_mode": "Shadow",
        "rule_authoritative": True,
        "production_admission": "NOT_GRANTED",
        "final": "SEALED",
        "hardware_qualification": "NOT_EVALUATED",
        "host_parity": "PASS",
        "rollback": "retain unchanged production Rule",
        "evidence_ref": "C3d receipt",
    }


def test_registry_cannot_promote():
    original = model()
    assert audit_model_evidence(original)["qualification"] == "HOLD"
    for field, value in {
        "qualification": "PASS",
        "runtime_mode": "Active",
        "rule_authoritative": False,
        "production_admission": "GRANTED",
        "final": "PASS",
        "hardware_qualification": "PASS",
        "contract_hash": "unknown",
        "artifact_hashes": {},
        "rollback": "",
    }.items():
        bad = deepcopy(original)
        bad[field] = value
        with pytest.raises(ValueError):
            audit_model_evidence(bad)


@pytest.mark.parametrize("value", [None, [], "wrong"])
def test_non_mapping_metadata_rejected(value):
    with pytest.raises(ValueError):
        audit_experiment_manifest(value)
    with pytest.raises(ValueError):
        audit_model_evidence(value)
