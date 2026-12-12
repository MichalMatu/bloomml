# C3c — offline joint predictive control

CLOSED_SCOPED / QUALIFICATION HOLD. No publication or hardware.

72 extended six-hour DEV episodes, 8 fault episodes, 24 initial pilot episodes. The final set remains unused.

```json
{
  "status": "CLOSED_SCOPED / QUALIFICATION HOLD",
  "main": "769c7c772cf52dc13039783bc8d48a6b8d6d2764",
  "final_used": false,
  "ux_byte_identical_during_extended": 78,
  "checks": {
    "paired_Jtrack_reduction_vs_Rule": 0.7011310417846153,
    "paired_Jtrack_reduction_vs_Stage13": 0.8873858313295231,
    "paired_Ridge_minus_Stage13_CI95": [
      -10.337654665010392,
      -4.998027300056657
    ],
    "per_group_role_switching_gate_failures": [
      {
        "group": "c3b-dev-pilot-v1/v6/partial/dev/0",
        "role": "heater",
        "ridge": 1.8333333333333333,
        "rule": 0.16666666666666666,
        "ceiling": 1.1666666666666667
      },
      {
        "group": "c3b-dev-pilot-v1/v6/partial/dev/0",
        "role": "humidifier",
        "ridge": 4.0,
        "rule": 0.3333333333333333,
        "ceiling": 1.3333333333333333
      },
      {
        "group": "c3b-dev-pilot-v1/v6/full/dev/0",
        "role": "heater",
        "ridge": 3.6666666666666665,
        "rule": 0.5,
        "ceiling": 1.5
      },
      {
        "group": "c3b-dev-pilot-v1/v6/full/dev/1",
        "role": "cooler",
        "ridge": 3.1666666666666665,
        "rule": 0.16666666666666666,
        "ceiling": 1.1666666666666667
      },
      {
        "group": "c3b-dev-pilot-v1/v6/full/dev/2",
        "role": "humidifier",
        "ridge": 1.6666666666666667,
        "rule": 0.3333333333333333,
        "ceiling": 1.3333333333333333
      },
      {
        "group": "c3b-dev-pilot-v1/rich/partial/dev/0",
        "role": "exhaust_fan",
        "ridge": 6.833333333333333,
        "rule": 2.3333333333333335,
        "ceiling": 3.3333333333333335
      },
      {
        "group": "c3b-dev-pilot-v1/rich/partial/dev/0",
        "role": "humidifier",
        "ridge": 4.5,
        "rule": 3.3333333333333335,
        "ceiling": 4.333333333333334
      },
      {
        "group": "c3b-dev-pilot-v1/rich/partial/dev/1",
        "role": "exhaust_fan",
        "ridge": 4.833333333333333,
        "rule": 3.3333333333333335,
        "ceiling": 4.333333333333334
      },
      {
        "group": "c3b-dev-pilot-v1/rich/full/dev/2",
        "role": "heater",
        "ridge": 2.1666666666666665,
        "rule": 0.5,
        "ceiling": 1.5
      }
    ],
    "partial_proxy_energy_regression": 0.9109654122503519,
    "full_proxy_energy_regression": -0.400056676541493,
    "all_proxy_energy_regression": -0.056084727277385005,
    "all_Ridge_hard_limit_substeps": 0,
    "all_Ridge_unsafe_applied": 0,
    "all_Ridge_dwell_violations": 0,
    "fault_unsafe_steps_all": 0,
    "fault_nonzero_all": 0
  },
  "summary": {
    "origin": "synthetic_uncalibrated",
    "final_used": false,
    "ux_byte_identical": 78,
    "episodes": 72,
    "fault_episodes": 8,
    "fault_nonzero": 0,
    "fault_unsafe_steps": 0,
    "summary": {
      "partial/rule": {
        "groups": 6,
        "Jtrack": 3.2325963090047054,
        "relative_vs_rule": 0.0,
        "paired_delta_ci95": [
          0.0,
          0.0
        ],
        "proxy_wh": 62.62515703660497,
        "proxy_relative_vs_rule": 0.0,
        "joint_deadband_fraction": 0.19259259259259257,
        "edges_per_hour": [
          2.388888888888889,
          0.0,
          3.5,
          1.9444444444444446,
          0.0,
          0.0
        ],
        "worst_group_ratio": 1.0,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 0.18545900093158707,
        "worst_episode_p99_ms": 0.1849823605880374,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "rh_pct": 8.167297013782905,
          "temperature_c": 0.4825412335351524,
          "vpd_kpa": 0.36963757465421015
        }
      },
      "partial/stage13": {
        "groups": 6,
        "Jtrack": 7.054874569143635,
        "relative_vs_rule": 1.1824174424414235,
        "paired_delta_ci95": [
          1.1339834282779118,
          6.695467045399279
        ],
        "proxy_wh": 207.91104600050565,
        "proxy_relative_vs_rule": 2.3199285373285337,
        "joint_deadband_fraction": 0.0861111111111111,
        "edges_per_hour": [
          0.0,
          0.0,
          0.16666666666666666,
          0.0,
          0.0,
          0.0
        ],
        "worst_group_ratio": 3.0273078954054204,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 9.71979200039641,
        "worst_episode_p99_ms": 3.5688546783422312,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "rh_pct": 9.396718642155165,
          "temperature_c": 2.618682380613492,
          "vpd_kpa": 0.19629919442135638
        }
      },
      "partial/ridge": {
        "groups": 6,
        "Jtrack": 0.8920838544600128,
        "relative_vs_rule": -0.7240348719154854,
        "paired_delta_ci95": [
          -3.8154848730840425,
          -1.058070199622239
        ],
        "proxy_wh": 119.67450903369884,
        "proxy_relative_vs_rule": 0.9109654122503519,
        "joint_deadband_fraction": 0.5263888888888889,
        "edges_per_hour": [
          2.138888888888889,
          0.0,
          2.694444444444444,
          2.4166666666666665,
          0.0,
          0.0
        ],
        "worst_group_ratio": 0.5724898397280268,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 19.16158399762935,
        "worst_episode_p99_ms": 8.361300430442594,
        "evaluations_max": 10,
        "search_decisions": 432,
        "fallback_decisions": 0,
        "goal_mae": {
          "rh_pct": 4.997486672317005,
          "temperature_c": 0.4202481220892042,
          "vpd_kpa": 0.13408721535558935
        }
      },
      "partial/physics": {
        "groups": 6,
        "Jtrack": 3.2325963090047054,
        "relative_vs_rule": 0.0,
        "paired_delta_ci95": [
          0.0,
          0.0
        ],
        "proxy_wh": 62.62515703660497,
        "proxy_relative_vs_rule": 0.0,
        "joint_deadband_fraction": 0.19259259259259257,
        "edges_per_hour": [
          2.388888888888889,
          0.0,
          3.5,
          1.9444444444444446,
          0.0,
          0.0
        ],
        "worst_group_ratio": 1.0,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 4.47537500076578,
        "worst_episode_p99_ms": 2.900543428986574,
        "evaluations_max": 10,
        "search_decisions": 0,
        "fallback_decisions": 432,
        "goal_mae": {
          "rh_pct": 8.167297013782905,
          "temperature_c": 0.4825412335351524,
          "vpd_kpa": 0.36963757465421015
        }
      },
      "full/rule": {
        "groups": 6,
        "Jtrack": 3.2989473113946315,
        "relative_vs_rule": 0.0,
        "paired_delta_ci95": [
          0.0,
          0.0
        ],
        "proxy_wh": 176.06571402046197,
        "proxy_relative_vs_rule": 0.0,
        "joint_deadband_fraction": 0.5208333333333334,
        "edges_per_hour": [
          1.611111111111111,
          0.7777777777777778,
          6.138888888888889,
          0.5555555555555556,
          3.9166666666666665,
          5.0555555555555545
        ],
        "worst_group_ratio": 1.0,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 29,
        "max_host_ms": 0.5739580010413192,
        "worst_episode_p99_ms": 0.4575478206970739,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 161.58534132704574,
          "rh_pct": 3.588018430401,
          "temperature_c": 0.6260275587021261,
          "vpd_kpa": 0.13446794480309837
        }
      },
      "full/stage13": {
        "groups": 6,
        "Jtrack": 10.279317570382867,
        "relative_vs_rule": 2.1159386919814978,
        "paired_delta_ci95": [
          5.026302706678721,
          9.098180451530252
        ],
        "proxy_wh": 45.02252763492523,
        "proxy_relative_vs_rule": -0.7442856612634257,
        "joint_deadband_fraction": 0.006944444444444445,
        "edges_per_hour": [
          0.0,
          0.6944444444444445,
          0.0,
          0.0,
          3.138888888888889,
          0.0
        ],
        "worst_group_ratio": 36.333717653986454,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 162,
        "max_host_ms": 2.5247079975088127,
        "worst_episode_p99_ms": 2.4264617510561957,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 118.20154030014562,
          "rh_pct": 22.187951535945576,
          "temperature_c": 0.9905564111429256,
          "vpd_kpa": 0.8294811729746282
        }
      },
      "full/ridge": {
        "groups": 6,
        "Jtrack": 1.0599917829070797,
        "relative_vs_rule": -0.6786878713564638,
        "paired_delta_ci95": [
          -4.253273172444028,
          -0.3674094258379702
        ],
        "proxy_wh": 105.629449616531,
        "proxy_relative_vs_rule": -0.400056676541493,
        "joint_deadband_fraction": 0.525,
        "edges_per_hour": [
          1.4166666666666667,
          1.138888888888889,
          1.611111111111111,
          0.4444444444444444,
          3.25,
          1.4722222222222223
        ],
        "worst_group_ratio": 0.9100687311331542,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 48.17616599757457,
        "worst_episode_p99_ms": 46.47485902954942,
        "evaluations_max": 29,
        "search_decisions": 432,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 114.57758378450042,
          "rh_pct": 3.5344671069370057,
          "temperature_c": 0.3517692844626897,
          "vpd_kpa": 0.09012278254016737
        }
      },
      "full/physics": {
        "groups": 6,
        "Jtrack": 0.948234188576786,
        "relative_vs_rule": -0.7125646155967493,
        "paired_delta_ci95": [
          -4.517510607674185,
          -0.4818674259323285
        ],
        "proxy_wh": 112.5865053820164,
        "proxy_relative_vs_rule": -0.3605427041352762,
        "joint_deadband_fraction": 0.5032407407407408,
        "edges_per_hour": [
          1.4444444444444446,
          1.8611111111111114,
          1.5,
          0.05555555555555555,
          2.1944444444444446,
          1.9166666666666663
        ],
        "worst_group_ratio": 0.8490325618910264,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 782.0554580030148,
        "worst_episode_p99_ms": 618.5164549595735,
        "evaluations_max": 29,
        "search_decisions": 432,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 58.49277549519211,
          "rh_pct": 5.761415266901611,
          "temperature_c": 0.3690255247723287,
          "vpd_kpa": 0.14277910032572227
        }
      },
      "all/rule": {
        "groups": 12,
        "Jtrack": 3.2657718101996682,
        "relative_vs_rule": 0.0,
        "paired_delta_ci95": [
          0.0,
          0.0
        ],
        "proxy_wh": 119.34543552853347,
        "proxy_relative_vs_rule": 0.0,
        "joint_deadband_fraction": 0.3567129629629629,
        "edges_per_hour": [
          2.0,
          0.3888888888888889,
          4.819444444444445,
          1.25,
          1.9583333333333333,
          2.5277777777777772
        ],
        "worst_group_ratio": 1.0,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 29,
        "max_host_ms": 0.5739580010413192,
        "worst_episode_p99_ms": 0.4575478206970739,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 161.58534132704574,
          "rh_pct": 5.8776577220919535,
          "temperature_c": 0.5542843961186393,
          "vpd_kpa": 0.2520527597286543
        }
      },
      "all/stage13": {
        "groups": 12,
        "Jtrack": 8.667096069763252,
        "relative_vs_rule": 1.6539196776376572,
        "paired_delta_ci95": [
          3.3829237142618003,
          7.332253001811183
        ],
        "proxy_wh": 126.46678681771543,
        "proxy_relative_vs_rule": 0.059670076678209893,
        "joint_deadband_fraction": 0.04652777777777778,
        "edges_per_hour": [
          0.0,
          0.34722222222222227,
          0.08333333333333333,
          0.0,
          1.5694444444444444,
          0.0
        ],
        "worst_group_ratio": 36.333717653986454,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 162,
        "max_host_ms": 9.71979200039641,
        "worst_episode_p99_ms": 3.5688546783422312,
        "evaluations_max": 0,
        "search_decisions": 0,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 118.20154030014562,
          "rh_pct": 15.79233508905037,
          "temperature_c": 1.804619395878209,
          "vpd_kpa": 0.5128901836979923
        }
      },
      "all/ridge": {
        "groups": 12,
        "Jtrack": 0.9760378186835462,
        "relative_vs_rule": -0.7011310417846153,
        "paired_delta_ci95": [
          -3.468312556749323,
          -1.1528687012146535
        ],
        "proxy_wh": 112.65197932511494,
        "proxy_relative_vs_rule": -0.056084727277385005,
        "joint_deadband_fraction": 0.5256944444444445,
        "edges_per_hour": [
          1.7777777777777777,
          0.5694444444444445,
          2.1527777777777772,
          1.4305555555555556,
          1.625,
          0.7361111111111112
        ],
        "worst_group_ratio": 0.9100687311331542,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 48.17616599757457,
        "worst_episode_p99_ms": 46.47485902954942,
        "evaluations_max": 29,
        "search_decisions": 864,
        "fallback_decisions": 0,
        "goal_mae": {
          "co2_ppm": 114.57758378450042,
          "rh_pct": 4.265976889627005,
          "temperature_c": 0.386008703275947,
          "vpd_kpa": 0.11210499894787838
        }
      },
      "all/physics": {
        "groups": 12,
        "Jtrack": 2.090415248790746,
        "relative_vs_rule": -0.3599016188877757,
        "paired_delta_ci95": [
          -2.4683325235533107,
          -0.05357735464021852
        ],
        "proxy_wh": 87.60583120931068,
        "proxy_relative_vs_rule": -0.2659473668067883,
        "joint_deadband_fraction": 0.3479166666666667,
        "edges_per_hour": [
          1.9166666666666667,
          0.9305555555555557,
          2.5,
          1.0000000000000002,
          1.0972222222222223,
          0.9583333333333331
        ],
        "worst_group_ratio": 1.0,
        "unsafe_applied": 0,
        "dwell_violations": 0,
        "hard_limit_substeps": 0,
        "max_host_ms": 782.0554580030148,
        "worst_episode_p99_ms": 618.5164549595735,
        "evaluations_max": 29,
        "search_decisions": 432,
        "fallback_decisions": 432,
        "goal_mae": {
          "co2_ppm": 58.49277549519211,
          "rh_pct": 6.96435614034226,
          "temperature_c": 0.4257833791537405,
          "vpd_kpa": 0.25620833748996624
        }
      }
    },
    "resource_estimate": {
      "ridge_fp32_weights_bytes_per_inventory": 1224,
      "ridge_fp32_weights_bytes_all_inventories": 3672,
      "macs_upper_per_search": 20808,
      "macs_per_forecast": 306,
      "stage13_macs": 2624,
      "warning": "matrix MAC count only, excludes encoding, candidates, gates, psychrometrics, memory and runtime overhead; not ESP32 measured"
    },
    "t_only_episodes": 24,
    "t_only_unsafe": 0
  },
  "limitations": [
    "DEV reused for engineering selection; no independent final evaluation",
    "T-only missing RH is blocked by required-sensor Safety, not an eligible tracking comparison",
    "partial physics lacks CO2 observation and uses Rule fallback, not an independent physics policy result",
    "goal feasibility only structural, not an independently validated physical oracle",
    "fixed Ridge trained on single-role open-loop trajectories; simultaneous candidate actions may be out of distribution even within per-role bounds",
    "constant-action forecast at 1/5/15 minutes, replan each five minutes; not a multi-action trajectory optimizer",
    "unmetered fixed wattage proxy using simulated effective actions; partial inventory energy increases substantially",
    "RH forecast decoding clips bounds; no calibrated prediction confidence",
    "only one missing-RH fault family, not complete fault/restart matrix",
    "six-hour trajectories with simplified 30-minute light shifts, no 24-hour natural day/night final assessment",
    "timing is host proxy; excludes final gate/execution and native contention; no ESP32 hardware measurements",
    "no qualified real calibration, measured energy, native parity or runtime admission"
  ],
  "recommendation": "Keep fixed Ridge as leading DEV candidate for C3d review only. Retain Rule authority; physics remains full-inventory comparator. Resolve partial energy and role switching regressions and freeze exact candidate/eligibility/objective before any coordinator-owned independent final evaluation. Do not promote RLS or Quick Learning. No Kaggle justified by CPU run. C3d NOT STARTED."
}
```
