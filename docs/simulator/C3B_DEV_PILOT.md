# C3b — offline DEV pilot

Status: HOLD / partial qualification. B0 research DTO and metrics; B1 both existing twins; B2 direct bounded ridge/RLS predictors; B3 shadow candidate only. No final seeds, hardware control, firmware, Kaggle or C3c. No publication.

Evidence: build/c3b-offline-20261211/{frozen_manifest,inventory,real_evidence,direction_probe,pilot,score_audit}.json. Manifest frozen before fitting.

## DEV scores (RH mode, VPD diagnostic separately)

{
  "RH_mode_DEV_scores": {
    "persistence": 0.2687795927910108,
    "fixed": 0.22435529016641884,
    "rls": 0.2580061165081611
  },
  "RLS_minus_best_persistence_fixed_paired_CI95": [
    0.01845249419048724,
    0.07973896085343979
  ],
  "full_inventory_scores": {
    "persistence": 0.36163339556148033,
    "fixed": 0.285291127075104,
    "rls": 0.31426237303830284,
    "physics": 0.2531427178301168
  },
  "per_inventory": {
    "t_only": {
      "persistence": 0.12582193827284707,
      "fixed": 0.12977661846165264,
      "rls": 0.14906342021157007
    },
    "partial": {
      "persistence": 0.3188834445387049,
      "fixed": 0.2579981249624999,
      "rls": 0.3106925562746102
    },
    "full": {
      "persistence": 0.36163339556148033,
      "fixed": 0.285291127075104,
      "rls": 0.31426237303830284
    }
  },
  "final_used": false,
  "note": "Exploratory DEV pilot, no final qualification; original curve is a diagnostic including both RH and VPD."
}

## Limitations

No admitted real calibration. Confidence remains below promotion threshold; collinear features, insufficient independent interval calibration, and sparse horizon validation. Quick learning comparison is exploratory: schedules, CO2 and energy not fully matched. No neural model selected; improve physical feature identifiability and matched excitation on DEV first. Do not start C3c or consume final split.

## Final scoped closeout

{
  "status": "CLOSED_SCOPED / QUALIFICATION HOLD",
  "main": "769c7c772cf52dc13039783bc8d48a6b8d6d2764",
  "train": 84,
  "dev": 18,
  "reserved_final": 18,
  "final_used": false,
  "scores_15": {
    "all": {
      "persistence": 0.37543920625682226,
      "fixed_ridge": 0.3038205898397168,
      "nominal_physics": 0.3329787431011752,
      "rls": 0.291628642208065
    },
    "t_only": {
      "persistence": 0.23683934299991494,
      "fixed_ridge": 0.20888170024855857,
      "rls": 0.21282938479371716
    },
    "partial": {
      "persistence": 0.4781365937436204,
      "fixed_ridge": 0.3691949603111569,
      "rls": 0.36987103059914167
    },
    "full": {
      "persistence": 0.4113416820269314,
      "fixed_ridge": 0.3333851089594348,
      "nominal_physics": 0.3329787431011752,
      "rls": 0.2921855112313361
    }
  },
  "paired_rls_minus_strongest_baseline_ci95": [
    -0.023532016009521838,
    0.0913581867354287
  ],
  "max_confidence_upper_bound": 5.200867906290141e-15,
  "drift_events": 1,
  "promotions": 0,
  "curves": {
    "1": [
      0.09096332822436047,
      0.07426812170417794,
      0.08197865597373728,
      0.0884473235187977,
      0.07965142026298504,
      0.07847934353166898
    ],
    "5": [
      0.13030910342150007,
      0.11519501942053724,
      0.10764954805816791,
      0.11389980749320501,
      0.10800948775436081,
      0.09801604083323516
    ],
    "15": [
      0.21025716919861176,
      0.18316206734492574,
      0.15871178924090076,
      0.1660472538515842,
      0.1642163737968725,
      0.14958196897057252
    ],
    "60": [
      0.3165834633105274,
      0.24474937067208608,
      0.23768567452487055,
      0.23452386329238392,
      0.2186447131156407,
      0.1976307646445673
    ]
  },
  "ux_unchanged": 78,
  "gates": {
    "B0": "research contract/split frozen; not runtime integration",
    "B1": "both twins directional checks; no admitted actual calibration",
    "B2": "DEV absolute 5/15-min goals met in pooled observed metrics; not final qualification; stratum-specific limits remain to be independently confirmed",
    "B3": "shadow adaptation implemented, superiority not established; no calibrated confidence, no qualified drift recovery or matched Quick Learning; atomic LKG persistence tested only for earlier 22-feature learner",
    "NN": "not justified by available evidence; not trained",
    "C3c": "NOT STARTED"
  },
  "recommendation": "retain Rule authority; fixed/nominal predictors for offline comparison only; keep RLS Shadow; request coordinator acceptance of scoped closeout before any additional calibration/excitation campaign or C3c"
}

Additional evidence: b2_metrics.json, b3_paired.json, b3_learning.svg, c3b_closeout.json, b2_design_freeze_v2.json, b3_design_freeze.json. Two independent prototypes retained; do not combine their different trajectories or metrics. First B2 implementation errors were corrected before fitting. Paired RLS candidate uses the exact second B2 dataset. Confidence remains diagnostic only; no promotion. Atomic persistence applies to the earlier Learner only, not a complete deployed persistence/restart contract. The previous Quick schedule is not an admissible matched experiment. No final seeds or physical controls used. All changes remain local.
