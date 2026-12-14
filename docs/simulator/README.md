# BloomML — symulator i MPC (research only)

**Historyczny checkpoint MPC (nie aktualny plan produktu): [kompletny checkpoint MPC](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-04-bloomml-mpc-resume-complete.md).**

- **[Historyczne wyniki i granice dowodu](RESEARCH_STATUS.md)**.
- **[Dawna roadmapa MPC](MPC_ROADMAP.md)** — archiwum, nie kolejność prac. Aktualny zakres określa [plan produktu](../PROJECT_ROADMAP.md); badania tylko dla konkretnego problemu ML.
- [Moduły, polecenia, tolerancje MPC](MPC_RESEARCH.md) · [Kaggle 2×T4 / Local Agent](KAGGLE_EXECUTION.md).
- [Fizyka R4](THERMODYNAMIC_CORE.md) · [Jakość R4](QUALITY_AND_OBSERVABILITY.md) · [publiczne datasety](PUBLIC_DATASETS.md) · [WUR](WUR_DATASET_EVALUATION.md).

**Historyczne dowody:** [R4 dual-T4](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-04-r4-dual-t4-stress.md), [MPC A–E przed hardeningiem](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-04-bloomml-mpc-sprint-a-e-research-gate.md), [ML/control readiness przed MPC](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-04-bloomml-ml-control-readiness-complete-checkpoint.md). Stare checkpointy i dokumenty v4 pozostają archiwum, nie konkurencyjnymi planami.

**Prawda operacyjna:** R4 numerycznie testowany, MPC działa w wybranych przypadkach, ale w macierzy trudnych warunków **19/22 MPC FAIL**. **MPC Kaggle sweep jeszcze nie ruszył**, choć wcześniejsza fizyka działała na 2 T4. Brak kalibracji rzeczywistej komory; Rule i fizyczne wyjścia nietknięte.
