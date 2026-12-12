# C3d — offline qualification closeout (2026-12-12)

**HOLD — no candidate passes all DEV gates. Research only; Rule authoritative, ML Shadow.**

Terminal receipts (agent-control):

- https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c3d-resume-20261212-v5.json
- https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c3d-diagnostics-20261212-v1.json
- https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c3d-objective-pilot-20261212-v1.json
- https://github.com/MichalMatu/bloomml/blob/agent-control/.agent/results/bloomml-c3d-horizon-pilot-20261212-v1.json

The checksummed recovery bundle is published on main at reports/ml/c3d_offline_20261212/research_recovery.tar.gz (a517cbf8); Q1 verified its exact SHA-256 against the published Git object. Exact experimental task payloads remain on agent-control. No FINAL seeds, hardware contact, safety changes or UX publication.

### Evidence

~~~json
{
  "status": "HOLD \u2014 no DEV-qualified candidate; C3d experiment execution closed",
  "base": "769c7c772cf52dc13039783bc8d48a6b8d6d2764",
  "tests": "33/33 focused Python PASS; 5-vector scalar FP32 host parity PASS; C3a-C3c retained",
  "baseline_216": {
    "balanced_energy_switch": {
      "episodes": 54,
      "energy_proxy_regression_episodes": 19,
      "tracking_gate_failures": 11,
      "switching_gate_failure_episodes": 11,
      "safety_or_dwell_failure_episodes": 11,
      "mean_tracking": 3.4575278754882546,
      "mean_proxy_wh": 357.7323026805175,
      "mean_rule_proxy_wh": 456.1227779448927
    },
    "strong_energy_switch": {
      "episodes": 54,
      "energy_proxy_regression_episodes": 17,
      "tracking_gate_failures": 12,
      "switching_gate_failure_episodes": 8,
      "safety_or_dwell_failure_episodes": 11,
      "mean_tracking": 4.026905805992982,
      "mean_proxy_wh": 290.6619678597213,
      "mean_rule_proxy_wh": 456.1227779448927
    },
    "strong_switch_energy": {
      "episodes": 54,
      "energy_proxy_regression_episodes": 17,
      "tracking_gate_failures": 12,
      "switching_gate_failure_episodes": 6,
      "safety_or_dwell_failure_episodes": 11,
      "mean_tracking": 4.638655421785344,
      "mean_proxy_wh": 292.86361229816936,
      "mean_rule_proxy_wh": 456.1227779448927
    }
  },
  "by_inventory": {
    "balanced_energy_switch/t_only": {
      "episodes": 18,
      "hard": {
        "humidity_high": 61128
      },
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 0,
      "tracking_fails": 0,
      "switching_fails": 0,
      "proxy_wh": 0.0,
      "rule_proxy_wh": 0.0
    },
    "balanced_energy_switch/partial": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 18,
      "tracking_fails": 0,
      "switching_fails": 11,
      "proxy_wh": 11660.687989106147,
      "rule_proxy_wh": 6159.489510681883
    },
    "balanced_energy_switch/full": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 1,
      "tracking_fails": 11,
      "switching_fails": 0,
      "proxy_wh": 7656.856355641799,
      "rule_proxy_wh": 18471.140498342324
    },
    "strong_energy_switch/t_only": {
      "episodes": 18,
      "hard": {
        "humidity_high": 61128
      },
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 0,
      "tracking_fails": 0,
      "switching_fails": 0,
      "proxy_wh": 0.0,
      "rule_proxy_wh": 0.0
    },
    "strong_energy_switch/partial": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 16,
      "tracking_fails": 0,
      "switching_fails": 8,
      "proxy_wh": 9401.380485170599,
      "rule_proxy_wh": 6159.489510681883
    },
    "strong_energy_switch/full": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 1,
      "tracking_fails": 12,
      "switching_fails": 0,
      "proxy_wh": 6294.365779254353,
      "rule_proxy_wh": 18471.140498342324
    },
    "strong_switch_energy/t_only": {
      "episodes": 18,
      "hard": {
        "humidity_high": 61128
      },
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 0,
      "tracking_fails": 0,
      "switching_fails": 0,
      "proxy_wh": 0.0,
      "rule_proxy_wh": 0.0
    },
    "strong_switch_energy/partial": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 17,
      "tracking_fails": 0,
      "switching_fails": 6,
      "proxy_wh": 9690.197190003939,
      "rule_proxy_wh": 6159.489510681883
    },
    "strong_switch_energy/full": {
      "episodes": 18,
      "hard": {},
      "unsafe": 0,
      "dwell": 0,
      "energy_fails": 0,
      "tracking_fails": 12,
      "switching_fails": 0,
      "proxy_wh": 6124.437874097206,
      "rule_proxy_wh": 18471.140498342324
    }
  },
  "partial_intermediate_levels": "4 cases; fan switching improved in selected regressions but energy worsened in all 4 versus prior ML; reject",
  "objective_pilot": "7 cases; 1 all-gate pass; all 4 partial track gates pass, 3/4 energy fail; original C3c weights improve full tracking but 3/3 energy fail",
  "cadence_pilot": "7 cases; 1 all-gate pass, every tracking KPI worsens vs same 5min policy, 3 new RH hard-limit cases; reject 15min",
  "t_only": "11/18 per variant have identical RH hard-limit excursions to Rule; 61128 substeps per variant; required RH missing, all outputs stopped, no physical eligibility; do not waive gate",
  "safety": "original 24h partial/full all ML variants zero hard, unsafe or dwell reported; 15min experimental variant had new humidity excursions; fault probes and 10 fault minutes with zero nonzero outputs/unsafe steps",
  "parity": {
    "compiler": "Apple clang version 21.0.0 (clang-2100.1.1.101)",
    "compile_seconds_host_measured": 0.9604802909962018,
    "parity_vectors": 5,
    "features": 34,
    "outputs": 3,
    "max_absolute_error": 2.7251390179117152e-05,
    "tolerance": 0.0002,
    "host_weights_bytes_fp32_per_inventory": 408,
    "host_scratch_features_bytes_fp32": 136,
    "host_output_bytes_fp32": 12,
    "method": "portable scalar FP32 C++17; compiler contraction disabled for reproducible oracle",
    "esp32_s3_timing": "NOT MEASURED"
  },
  "resources": {
    "ridge_weights_bytes_fp32_one_inventory": 1224,
    "ridge_weights_bytes_fp32_all_three_inventories": 3672,
    "feature_scratch_bytes_fp32": 136,
    "output_scratch_bytes_fp32": 12,
    "macs_per_forecast": 102,
    "macs_upper_per_search_at_68_candidates": 20808,
    "host_timing": "Measured in local agent host task; compiler and CPU specified in receipt.",
    "esp32_s3_timing": "NOT MEASURED; no physical device used.",
    "esp32_ram_flash_cpu": "Static FP32 array size and scalar MAC count are estimates only; stack, flash placement, compiler, PSRAM, scheduler and native contention require separate device measurement."
  },
  "limitations": [
    "fixed Ridge trained on single-role trajectories, joint actions potentially OOD; no qualified adaptation",
    "synthetic uncalibrated energy proxy, no measured Wh",
    "Stage13 24h compared only three targeted full cases; full paired aggregate not qualified",
    "host scalar numeric parity only, not full native feature/decision parity; native timing NOT MEASURED",
    "T-only remains blocked by required RH; all gates unchanged",
    "no FINAL access, no physical operations, no UX changes"
  ],
  "next": "Coordinator review of HOLD. New evidence needed: joint-actuation identification and calibrated closed-loop model adequacy, not another blind weight sweep. Keep Rule authoritative, ML Shadow; RLS and Quick Learning preserved, not qualified.",
  "evidence_sha256": {
    "build/c3d-offline-20261211/report.json": "81f125faf74a59a20f30ffc0009f9ea0b8dcc4c6ec44fd800c07c61208c3a317",
    "build/c3d-offline-20261211/candidate_freeze.json": "e6a20af380051472eb726707203e03b82689bc87690a2cbb18592dac868ea18f",
    "build/c3d-offline-20261211/episodes.json": "9c10c05ab9965e40f0f4e3b40b2c28dca93f07d16f4ffa50873d27ed1df5afa7",
    "build/c3d-diagnostics-20261212-v1/diagnostic.json": "ef01e4720b5efc43e39b84da78bba1891ea123811c5c991d4128a7fecf89639e",
    "build/c3d-diagnostics-20261212-v1/pilot_design.json": "4c9d3e41ede652e2b846306e1b79a11c9e370ae07bff7561c670c96ba3e23d82",
    "build/c3d-diagnostics-20261212-v1/pilot.json": "f7b74415f57e1c8f0778f78c8fdb64d7c9a78e38352970af616c53e55670ec4a",
    "build/c3d-objective-pilot-20261212-v1/design.json": "c4cf15cc036bb1831eaef0b2fe89b3b41407826e28af7bdcfeda1c51fff2ec80",
    "build/c3d-objective-pilot-20261212-v1/report.json": "d61e320f4cfcd60c75273288a6add1694c03ef123efb3e0b233e4c45a33de074",
    "build/c3d-horizon-pilot-20261212-v1/design.json": "b3f625f8bef91b0561e3d772822e46ec796fae0ae24327a072ae006b15c1954d",
    "build/c3d-horizon-pilot-20261212-v1/report.json": "506057a41954976121252a31d066962c5a43bb8477cc02829e7ae54fb498087f",
    "build/c3b-offline-20261211/frozen_manifest.json": "8866e1b9f49d5f102c4fef3da33027df120beb26b3a64ec973f8887a90524465",
    "build/c3b-offline-20261211/fixed_models.npz": "ddfb900bc557be5c0732544ad4885b86ddf9a6cebcb1383da2cda98c04b207d6",
    "build/c3b-offline-20261211/b3_design_freeze.json": "4a01b13a2308514b76a41bf29eee6c269d1cd9e49f54be58b8019035c19bee27"
  },
  "source_sha256": {
    "docs/simulator/C3A_METHODOLOGY.md": "4753f8477e568efc54b7c3fb9f0776c70b21736412456687d46d7e93fb035903",
    "docs/simulator/C3B1_ITERATION.md": "797f9080056b4735ec546afa7a08d520e8fd0e303bdb5afda8561db3c1ba012d",
    "docs/simulator/C3B_DEV_PILOT.md": "b0258d78a457da2d2f0bc1d0c69577f449138ad6224d9e32236a1e97f93bb7d7",
    "docs/simulator/C3C_JOINT_CONTROL.md": "1b613f170aae4860d828516808f0129e87050f239f92c2879842e695bcbd0248",
    "lib/environment_control/src/climate/PortableRidgePredictor.h": "49273aaf1462ccabc46ccca6e9f8eb8c637a89b7aea772b529af414fb4b29808",
    "tests/test_adaptive_contract.py": "18ea5c4cf0d0b3fede549c710ba441e1bede70687132fcb338e26c5e6d0d3437",
    "tests/test_adaptive_paired_eval.py": "12acac968fd0ceb61c8d6026abf7757d60bbf0486669e25f0a0993a88bd16a13",
    "tests/test_adaptive_persistence.py": "0d83dde9ce31b7c1385cf83dc6699010649ab60f021b0a2a0425382507b87856",
    "tests/test_adaptive_predictive.py": "4b870c5795d71280dc1778ed857afd3c6b24fd5a3e1529c08b3fcba2f2feba93",
    "tests/test_adaptive_predictor.py": "44e9ac8acfdf8575fc57806ffb62b45ad901a51ceaff882509a83542ae3a6efb",
    "tests/test_adaptive_reduced.py": "08b980c0825fbb8ed85835139e31e30d8fd021b4c8eeb27cc93e1eda7e2f700c",
    "tests/test_adaptive_reduced_store.py": "965d7472e9384f95dece48f49f21b7173f3e28cb692726b05da1eb21349e6a50",
    "tests/test_c3c_joint_search.py": "4263f2144fb610ae550fa57e93fcda1e078b930abb2cef16c4e6a9c37c6e1bc4",
    "tests/test_c3d_offline/portable_ridge_smoke.cpp": "90c276bde238189196113eccc9b7da5344cfe07b015e81e535ae7f54f365d6b8",
    "tests/test_c3d_offline_qualification.py": "7a018219b3ab45eb8abd54ed6e0a2dcc1a1bd955033248aaa09324a55dc02cb2",
    "tools/ml/adaptive_contract.py": "b0d1ebed0455402c447d3e4648aaee33a0f8cb1ffa50cd9e9a1c38be1b38e3d4",
    "tools/ml/adaptive_evidence.py": "d2c8cf14fd2abc17fff2295e2a49b2db177dbc81e24c00b5c1577d75b6cd2821",
    "tools/ml/adaptive_paired_eval.py": "4500743595a7862dc3bb5061eea304c0e7903bacda1f2626628b59f96bae9c6b",
    "tools/ml/adaptive_persistence.py": "1fc3fb2efe4fdd33565b3945608ea975684419f8588d3f168cb55750708113bc",
    "tools/ml/adaptive_pilot.py": "71c0a363093eaf84c43179840072c43897ef7418d7e01853a48a5d681e1bd046",
    "tools/ml/adaptive_predictive.py": "f932e6ac60b3c75a1659451cc02b7da1a1d4e5d9fe3a71b99c21ec4e85ad469a",
    "tools/ml/adaptive_predictor.py": "17c93f7958a1ed25abe54a07cab3c279cfaaf85b6aeab2e897cc1c40625330bc",
    "tools/ml/adaptive_quick_compare.py": "957abf751a26e8dd5910d48b8cc1745fc12b07d4db4981ac8b93744bff8538c3",
    "tools/ml/adaptive_reduced.py": "009a1095c8464faaa828ab187c180193ee1e12a4986fddec894af8dcfa3a4abb",
    "tools/ml/adaptive_reduced_store.py": "19cd7579a6556b0d9a2a2122e35cc2b82955347ae757144654ad9f09bffa861a",
    "tools/ml/c3c_cpu_pilot.py": "823bf50a6dd7afc4dbd46ac5dd8bf67489bb64b11c695df97b3b469946f19835",
    "tools/ml/c3c_extended_dev.py": "5561e43bd16f800a8ee4012c38151b57adbd1b5b337a59dff80af014898bbf57",
    "tools/ml/c3c_joint_search.py": "ca6c9a7fe4467a8d3125a6e58b0a6fa3d5d8337ae2bc34fb035251e4a45e8de0",
    "tools/ml/c3d_offline_qualification.py": "558e2950f8bece95f30f55f1b9129c0b18e6847cb52fed19e635e89ce60ab4f7"
  },
  "local_recovery_bundle": {
    "path": "build/c3d-closeout-20261212-v1/c3-research-recovery.tar.gz",
    "sha256": "f2bb29d94d0975b0a48693348d61f61db5aa854acddb2f3af33505e290cb9887",
    "bytes": 129868
  },
  "ux_paths_unchanged": 78,
  "final_used": false,
  "publication": "pending normal unskipped gates; no runtime model admission"
}
~~~
