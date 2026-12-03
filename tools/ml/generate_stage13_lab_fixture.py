"""Generate host-only C++ fixture from the existing Stage13 model; never train."""

import argparse
import hashlib
from pathlib import Path

import numpy as np

from tools.ml.climate_input import CLIMATE_V6_CONTRACT_PATH
from tools.ml.climate_model_artifact import load_portable_model
from tools.ml.climate_trace_io import iter_climate_trace_ndjson_records
from tools.ml.contract import load_contract


def array(name, values):
    flat = np.asarray(values, dtype=np.float32).ravel()
    literals = [float(v).hex() + "f" for v in flat]
    lines = [", ".join(literals[i : i + 6]) for i in range(0, len(literals), 6)]
    return f"inline constexpr float {name}[] = {{\n" + ",\n".join(lines) + "\n};\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    base = Path("reports/ml/climate_v6_model_stage13_compat")
    model = load_portable_model(base.with_suffix(".npz"), base.with_suffix(".json"))
    contract = load_contract(CLIMATE_V6_CONTRACT_PATH)
    if (
        model.metadata.contract_hash != contract.hash_hex
        or model.metadata.feature_names != contract.feature_names
        or model.metadata.output_names != contract.outputs
    ):
        raise ValueError("Stage13 contract mismatch")
    if model.hidden_units != (32, 32):
        raise ValueError("unexpected hidden shape")
    records = list(
        iter_climate_trace_ndjson_records(Path("tests/fixtures/climate_runtime_replay.ndjson"))
    )
    features = np.asarray([r["features"] for r in records], dtype=np.float32)
    assert features.shape == (12, 44)
    predictions = model.predict(features)
    header = "#pragma once\nnamespace stage13_fixture {\n"
    header += f'inline constexpr char contract_hash[] = "{contract.hash_hex[:12]}";\n'
    digest = hashlib.sha256(base.with_suffix(".npz").read_bytes()).hexdigest()
    header += f'inline constexpr char model_sha256[] = "{digest}";\n'

    for name, value in zip(("w1", "b1", "w2", "b2", "w3", "b3"), model.weights, strict=True):
        header += array(name, value)
    header += array("features", features) + array("expected", predictions) + "}\n"
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(header, encoding="utf-8")
    print("STAGE13_ARTIFACT_VALIDATED", model.parameter_count, len(records), contract.hash_hex)


if __name__ == "__main__":
    main()
