# BloomML — active ML-first roadmap

[ML_FIRST_CONTRACT.md](ML_FIRST_CONTRACT.md) defines target; [CURRENT_STATUS.md](CURRENT_STATUS.md) owns actual progress. 2026-12-14.

| Order | Scope / status |
| --- | --- |
| Now | CORE SIMPLIFICATION + RUNTIME UNLOCK: remove obsolete application admin/HTTPS/proof/session and redundant product gates; ESP-owned durable configuration; actual normal Shelly and RF433 control; one shared UI and existing SD logger. OPEN. |
| C4 | Resume actual temperature control with fresh inside measurements, Targets, existing Rule/ML Shadow, Safety, OutputSupervisor, physical evidence and SD correlation. Then separately authorized mapped loads and measured response. Paused until current scope accepted. |
| C3 | Model quality / adaptation research HOLD: C3d 216/216 DEV episodes, 33/33 focused tests, host scalar FP32 parity; none of three candidates passed all DEV gates. Reuse real/calibrated trajectories for a new hypothesis; no speculative synthetic sweep or FINAL claim. [C3d closeout](simulator/C3D_OFFLINE_QUALIFICATION.md). |
| C5 | Qualified ML primary with deterministic fallback and independent Safety; real trajectories, measured quality/resource/learning evidence before authority change. |
| C6 | Minimal UI convergence and actual history/decision evidence as needed in each functional increment; no redesign or second logger. |

M01–M06, TL08, stabilization and C0–C2 closed in recorded scopes. Q1 and P1 accepted within limitations. Reuse [M03 inputs](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-28-bloomml-m03-configurable-inputs.md), [M04 outputs](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-28-bloomml-m04-configurable-outputs.md), [M05 Rule](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-11-28-bloomml-m05-multiparameter-rule.md), [C1 subset](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-12-11-bloomml-c1-subset-qualification.md) and [C2 compiler](https://github.com/MichalMatu/bloomml/blob/e7dc66b3a553d4b2ed7ae06fcec088e96fdb51a7/docs/checkpoints/2026-12-11-bloomml-c2-neutral-compiler.md) evidence. No repeat merely because access model changed. Prior H0/H1/H2/H3 labels describe historical qualification scope, not mandatory product lock states. Real Safety, actual evidence and hardware scope remain applicable. Rule authoritative, ML Shadow; no unqualified ML authority.

Input + available goals/equipment -> one joint adaptive controller -> independent Safety -> one execution owner -> observed effect and SD -> local learning. Same architecture for partial and full supported inventory.

Historical sequencing and detailed prior gate evidence: [Git history](https://github.com/MichalMatu/bloomml/blob/57db3abaea6167fb95ca2a23735fd9d072f65c8b/docs/PROJECT_ROADMAP.md).
