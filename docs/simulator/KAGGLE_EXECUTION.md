# BloomML — Kaggle 2×Tesla T4 / Mac Local Agent

**Purpose:** offline compute on demand for a specific question in [ML-first contract](../ML_FIRST_CONTRACT.md) and [single roadmap](../PROJECT_ROADMAP.md). Prior C3/MPC experiments are historical; no automatic continuation. Dual-T4 physics verified historically; fresh access, quota and assigned accelerators require verification. No cloud runtime dependency.

## Istniejące połączenie (R4 — historyczny, nie MPC)

`GitHub main SHA (research code) → Mac Local Agent → prywatny notebook Kaggle → manifest → Local Agent → audyt`. Token Kaggle jest wyłącznie na Macu; nigdy w czacie, repo, notebooku czy wyniku testu. Operacje uruchamiane **na żądanie**, bez CI/GitHub Actions.

Sprawdzony notebook **physics R4**, private: https://www.kaggle.com/code/meeehooow/bloomml-r4-physics-stress . Źródło: `notebooks/BloomML_Kaggle_R4_Stress.ipynb`, runner `tools/ml/kaggle_r4_stress_runner.py`. Wymaga dwóch **oddzielnych** `cuda:0` i `cuda:1` (Tesla T4), bez automatycznej podmiany CPU. Kaggle ma ograniczenia quota/runtime i może nie udostępnić obu GPU.

**Dowody R4, nie uruchamiaj ponownie bez powodu:** R2 pilot `84ee2245550b095422a9e5dd6c74834bd1ecc8f4`; R4 V1 `c9e5d2e37e02aa345d25606120416b357175d296`; R4 V2 `05953e0139cfc31c7ba1fde6ba181d6a90bb9fb3`, 8192 komór i 24 424 020 substeps, dwa GPU COMPLETE, min RH 6.65%, max |water residual| ~3.8e-14 kg, 25 CO₂>2000 ppm. [Szczegółowy raport](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-04-r4-dual-t4-stress.md). To **nie** test MPC, nie empiryczna kalibracja ani benchmark speedup na tym samym CPU.

Przykład diagnostyki istniejącego uruchomienia na Macu (bez sekretów):

```bash
kaggle kernels status meeehooow/bloomml-r4-physics-stress
mkdir -p /tmp/bloomml-kaggle-check
kaggle kernels output meeehooow/bloomml-r4-physics-stress --file-pattern 'r4_stress_manifest' -p /tmp/bloomml-kaggle-check
PYTHONPATH=. python -m tools.ml.research_evidence /tmp/bloomml-kaggle-check/bloomml-r4/r4_stress_manifest.json --root .
```

Nie traktować starego manifestu jako dowodu nowego SHA: weryfikować commit, nazwę notebooka, kompletny run i próbki scalar↔CUDA. Wymagać dwóch kart, bez fabrykowania `COMPLETE`.

## Active ML-first training and evaluation

1. Fresh main/Local Agent; pin source and dataset. Existing Mac Kaggle CLI and private notebooks; verify access/quota/devices without exposing secrets.
2. Predeclare optional goals, capability masks, partial/full inventories, objective/acceptance limits, faults and independent train/validation/holdout. Preserve burned seeds and rejected candidates.
3. Local CPU pilot; reuse calibration, physics, replay, Stage13 weights and baselines. Understand failures before scaling.
4. Reuse compatible runners, add only necessary versioned training/evaluation runner. R4 physics is not climate-v6 training or MPC. Measure useful CPU/GPU throughput and parity. Two T4s have separate memory.
5. Bounded offline workloads: subset coverage, domain randomization, disturbance, lag and faults; adapted vs fixed ML vs Rule on identical conditions. Measure prediction, joint tracking, feasibility, energy/proxy, switching, safety/fallback, worst case, sample efficiency. Synthetic is not empirical.
6. Verify downloaded manifest: source/notebook/runner, data/schema/model hashes, masks, seeds/splits, GPU/CPU timing, work/device, VRAM, metrics and failures. Require complete outputs, independent oracle and Python/C++ parity for ESP32 export.
7. Kaggle pretraining/initial priors complement mandatory local adaptation. Quality and physical admission separate. No runtime dependency or authority from cloud result.

No private logs, credentials or identities uploaded; only approved sanitized,
synthetic or public data. Current access not reverified; no job launched.
