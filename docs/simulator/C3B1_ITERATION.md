# C3b.1 — one targeted iteration

{
  "status": "CLOSED_SCOPED / QUALIFICATION HOLD",
  "main": "769c7c772cf52dc13039783bc8d48a6b8d6d2764",
  "final_used": false,
  "ux_unchanged": 78,
  "identifiability": {
    "active_channels": 36,
    "full_rank": 17,
    "condition_pass": 17,
    "excitation_gate_pass": 17
  },
  "comparisons": {
    "t_only": {
      "groups": 6,
      "strongest_fixed_DEV_baseline": "reduced_ridge",
      "means": {
        "persistence": 0.23683934299991494,
        "fixed_ridge": 0.20888170024855857,
        "reduced_ridge": 0.208164091799156,
        "reduced_rls": 0.2030092392134274
      },
      "rls_relative_improvement": 0.024763409198845756,
      "rls_minus_baseline_ci95": [
        -0.02323337630204601,
        0.011728455582147218
      ],
      "interpretation": "DEV-selected baseline diagnostic, not final inference"
    },
    "partial": {
      "groups": 6,
      "strongest_fixed_DEV_baseline": "fixed_ridge",
      "means": {
        "persistence": 0.4781365937436204,
        "fixed_ridge": 0.3691949603111569,
        "reduced_ridge": 0.4170596518186011,
        "reduced_rls": 0.3924006882687516
      },
      "rls_relative_improvement": -0.06285494238067857,
      "rls_minus_baseline_ci95": [
        -0.16974729990312776,
        0.2885969978400469
      ],
      "interpretation": "DEV-selected baseline diagnostic, not final inference"
    },
    "full": {
      "groups": 6,
      "strongest_fixed_DEV_baseline": "causal_physics",
      "means": {
        "persistence": 0.4113416820269314,
        "fixed_ridge": 0.3333851089594348,
        "reduced_ridge": 0.3504277701444683,
        "causal_physics": 0.33200105956734055,
        "reduced_rls": 0.3316275840742678
      },
      "rls_relative_improvement": 0.0011249225937997598,
      "rls_minus_baseline_ci95": [
        -0.1001146085039963,
        0.10512651673294722
      ],
      "interpretation": "DEV-selected baseline diagnostic, not final inference"
    }
  },
  "paired_CI95_rls_minus_oracle": [
    -0.01735026121768999,
    0.13289955876227016
  ],
  "paired_CI95_rls_minus_reduced_ridge": [
    -0.06442036078353461,
    0.04496023879028048
  ],
  "absolute_gate_failures": [],
  "quick": {
    "groups": 18,
    "matched_planned_duty_and_edges": 18,
    "identical_schedule_groups": 6,
    "both_diagnostic_hits": 0,
    "diagnostic_30pct": 0,
    "safety_violation_groups": 6,
    "qualified": 0,
    "final_used": false,
    "limitation": "Matched planned command effort and edges; effective duty reported, not actual energy. Common reset probe is synthetic DEV diagnostic, no independent interval qualification; no promotion or Quick acceptance."
  },
  "checkpoint_receipts": [
    {
      "inventory": "t_only",
      "horizon": 1,
      "fit_transitions": 180,
      "exact_resume": true,
      "checkpoint_sha": "6b1f010a385fb97ea37f93f3cf77a50b4b1b532c93f6452f2e6c4f23027a2350"
    },
    {
      "inventory": "t_only",
      "horizon": 5,
      "fit_transitions": 36,
      "exact_resume": true,
      "checkpoint_sha": "d636d431213bcae49a0b1699b1128cda8dd8c58333781a7c464032584ecc2938"
    },
    {
      "inventory": "t_only",
      "horizon": 15,
      "fit_transitions": 12,
      "exact_resume": true,
      "checkpoint_sha": "53b100d3d5652def89e46851d8a8082a58288332e36252819e70242be8e6dde2"
    },
    {
      "inventory": "t_only",
      "horizon": 60,
      "fit_transitions": 0,
      "exact_resume": true,
      "checkpoint_sha": "577395f998ed41615e2e647fe3b243b51d66b16b5ae3ebaa9ab88a0d73ea0585"
    },
    {
      "inventory": "partial",
      "horizon": 1,
      "fit_transitions": 180,
      "exact_resume": true,
      "checkpoint_sha": "cb0db0e38199b1cdc0b0323d8545686d7f54afeb7a4787d45bf29425b6db852d"
    },
    {
      "inventory": "partial",
      "horizon": 5,
      "fit_transitions": 36,
      "exact_resume": true,
      "checkpoint_sha": "935a6ea9fe3c2927cd999cedb7461aa156927cb8244b86b39f4527101beaf5fe"
    },
    {
      "inventory": "partial",
      "horizon": 15,
      "fit_transitions": 12,
      "exact_resume": true,
      "checkpoint_sha": "6744c738101eb0da68070a72c4fc6f113364ca3a4054428838c57b2abf918777"
    },
    {
      "inventory": "partial",
      "horizon": 60,
      "fit_transitions": 0,
      "exact_resume": true,
      "checkpoint_sha": "a1774ea5d9dfb357c29a11fc1e86c790431cabab92474b4cf2d42725da9d265f"
    },
    {
      "inventory": "full",
      "horizon": 1,
      "fit_transitions": 180,
      "exact_resume": true,
      "checkpoint_sha": "52d8e12563738403c51dcdac1cf7b374fd8b52b1981e21e151746e3dd77dc198"
    },
    {
      "inventory": "full",
      "horizon": 5,
      "fit_transitions": 36,
      "exact_resume": true,
      "checkpoint_sha": "36556b8cde2f7f2d545c99c4398a3c6c1f6067512e66abc910db9179872e825f"
    },
    {
      "inventory": "full",
      "horizon": 15,
      "fit_transitions": 12,
      "exact_resume": true,
      "checkpoint_sha": "70928941e61ee17898fef3f10abc67a30360e111874709c8eff770b71be2fce5"
    },
    {
      "inventory": "full",
      "horizon": 60,
      "fit_transitions": 0,
      "exact_resume": true,
      "checkpoint_sha": "c1d244a43266044778428ee83fdbf328573d208b1aa5ccc6fa03a29323122475"
    }
  ],
  "qualification": {
    "RLS": "NOT QUALIFIED: insufficient excitation, no independent interval qualification, no confirmed >=10% advantage, no qualified drift recovery",
    "Quick Learning": "NOT QUALIFIED: no matched pair achieved diagnostic gate, six groups had safety violations, no actual energy evidence",
    "persistence": "PASS for offline reduced learner checkpoint integrity and exact deterministic resume; no deployed restart or hardware qualification",
    "real_calibration": "NOT ADMITTED"
  },
  "C3c_recommendation": "Use original fixed Ridge as the single learned predictor for research comparisons in C3c, if separately authorized. Compare against nominal physics with causal lag on full inventories, persistence on all inventories, retain Rule authority. RLS stays Shadow, Quick Learning disabled, no NN. This is a conservative DEV engineering choice, not a qualified deployment recommendation.",
  "C3c": "NOT STARTED",
  "C3b2": "NOT STARTED"
}

Original criteria unchanged. Rank deficiency caused by exact redundant constant columns, insufficient independent actuator excitation and short horizon-specific fit sets. Reduced channel bases improve identifiability on 17/36 observed one-minute channels; absence of excitation in remaining channels is not hidden by pruning. No interval calibration, real calibration, safety or energy qualification. All DEV outcomes exploratory. Quick Learning uses equal planned pulse multiset and edges; six single-role groups have identical orders and no informative comparison. Actual simulated duty is logged, not measured energy. Physics compared on full inventory at common origins only. No final seed consumption, hardware, cloud, publication or next iteration. Artifacts under build/c3b-offline-20261211/c3b1/.
