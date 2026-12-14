# Research Lab — active tooling and model evidence

Product authority: [ML-first](../ML_FIRST_CONTRACT.md), [current status](../CURRENT_STATUS.md), [single roadmap](../PROJECT_ROADMAP.md). [C3 methodology](C3A_METHODOLOGY.md) is a reusable historical experiment contract, not mandatory work order. [C3d closeout](C3D_OFFLINE_QUALIFICATION.md) is retained HOLD evidence, not a work order. [Historical research](RESEARCH_STATUS.md) remains historical. Owner decision 2026-12-14: research/simulator/Kaggle only for a specific ML/product problem, not an independent roadmap or speculative campaign. [Product roadmap](../PROJECT_ROADMAP.md) owns order; no automatic return to MPC or C3d.

## Experiment intake (metadata only)

Reuse `tools/ml/research_evidence.py`. The existing R4 numerical audit remains the default. New experiment manifests use schema `bloomml-research-experiment-v1` and carry source SHA, configuration/contract/dataset-manifest hashes, dependency hashes, experiment ID, hypothesis, methodology, data domain, baseline and metric IDs, existing acceptance references, limitations and TRAIN/DEV group IDs, family hashes and seeds. FINAL must remain exactly run=false, seeds=null. Validate with `python -m tools.ml.research_evidence manifest.json --kind experiment`. The validator rejects duplicate groups, cross-split parameter family and seed reuse within the manifest. It does not prove installation independence, detect all near duplicates or attest source/data hashes independently: review these and the burned-seed inventory under C3 methodology before a future run. No new experiment or FINAL access authorized by Q1.

Freeze design before executing; record actual results, negative cases, uncertainty, source/dependency identity, timing, resource estimates versus measurements, paired baseline evidence, and output artifact hashes with existing receipts. No numerical threshold changes. Synthetic, calibrated synthetic, own-box replay and external transfer are separate domains.

## Model evidence registry

Use existing artifact metadata (climate_model_artifact.py for Stage13, C3 frozen manifest/report for Ridge), not a new binary format. An optional versioned evidence record uses schema `bloomml-model-evidence-v1` with candidate/model family, source and contract hashes, dependency/artifact hashes, methodology, limitations, parity status, rollback and evidence reference. Validate with the same CLI and `--kind model`. This Q1 metadata gate accepts HOLD/Shadow only, Rule authoritative, no hardware evaluation, FINAL sealed, production admission NOT_GRANTED. It cannot change a production model, runtime permissions or the independent qualification contract.

Existing records, not newly qualified models:

| Family | Canonical evidence | Status |
| --- | --- | --- |
| Stage13 44/6 fixed MLP | [C3 methodology](C3A_METHODOLOGY.md); portable metadata in climate_model_artifact.py | Shadow baseline; no production promotion |
| C3 Ridge candidates | [C3d closeout](C3D_OFFLINE_QUALIFICATION.md), frozen manifest and fixed_models.npz hashes in that receipt | HOLD; scalar host FP32 parity only; no native timing or FINAL |
| Historical R4/MPC | [Historical research](RESEARCH_STATUS.md) | Historical numerical/simulation evidence; no admission |

Do not invent complete manifests for incomplete legacy evidence. Missing data or unavailable evidence remains explicitly unresolved. Rollback retains the existing Rule authority and unchanged deployed artifacts. A metadata PASS is not model qualification.

## Evidence and artifact retention

- Git: retain source, small versioned metadata, hashes, design, failure summaries and immutable receipt links. Existing numerical reports and qualification contracts stay authoritative.
- Durable artifact storage: retain necessary trained weights, exact experiment manifests/configs, replay provenance and bounded raw observations as checksummed bundles with source identity and a verified recovery route. Private evidence must stay private; do not include credentials, FINAL material, or unrelated UX in research bundles.
- Local reports/build: generated build products and scratch caches are disposable only after required evidence is separately recovered and verified. Do not treat a local archive or remote task receipt alone as proof of a recoverable remote binary.
- C3 recovery: canonical hashes and original receipt links are in the [C3d closeout](C3D_OFFLINE_QUALIFICATION.md) and [handoff](../NEXT_CHAT.md). Q1 checks the existing archive bytes and referenced TRAIN/DEV evidence without extracting datasets. A missing/mismatched archive is BLOCKED; the canonical 129868-byte C3 research recovery bundle is retained in Git on main (a517cbf8), SHA-256 f2bb29d94d0975b0a48693348d61f61db5aa854acddb2f3af33505e290cb9887, verified against the published Git object. The separate pre-sync source backup remains local. Do not rerun C3 to recreate a missing artifact automatically.
