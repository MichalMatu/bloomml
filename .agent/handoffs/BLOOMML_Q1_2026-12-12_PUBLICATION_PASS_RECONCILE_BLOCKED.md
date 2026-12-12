# BloomML Q1 — publication PASS, local reconciliation BLOCKED

Date: 2026-12-12. Coordinator handoff. Q1 remains PARTIAL/HOLD, not CLOSED.

## Published source and evidence

- Base: a517cbf8c765eae1e8864bd734c43a3f1be1b60e.
- Published main: 76789f7b6676e9bc0a956f94d3add1686cf39005, 29 scoped paths, 1774 additions/81 deletions; normal pre-commit and pre-push hooks passed.
- Publication terminal receipt: [.agent/results/bloomml-q1-publication-gate-20261212-v1.json](../results/bloomml-q1-publication-gate-20261212-v1.json). 16 required stages PASS: pytest 856 passed/7 skipped (863 total), frontend 207, host CTest 77, display 9, two Stage28D suites (individual count unavailable), architecture, docs, clang-tidy and three IDF profiles. 78 UX paths verified unchanged after publication. No hardware or FINAL.
- Exact quality report in detached verification worktree under build/q1-publication-prepare-20261212-v1/exact-candidate/build/quality-aff5875492d449b39829efe105ec3147/report.json; SHA256 0e53b184e316f8a924f0da2593ef75ac7b2eceb55d7ceb8f3a986882072098fa. Report and stage logs checked against their digests by publication task.
- C3 canonical archive is already on main: reports/ml/c3d_offline_20261212/research_recovery.tar.gz, SHA256 f2bb29d94d0975b0a48693348d61f61db5aa854acddb2f3af33505e290cb9887. Published object verified; 13/13 referenced local evidence files verified. C3 HOLD, Rule authoritative, ML Shadow, FINAL sealed, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO activation CLOSED.

## Q1 package outcomes

- A: four logical domains, development-domain guard, documentation gate, repo doctor, FAST/SCOPED/FULL entrypoints. Python 3.11 contract remains; actual publication environment 3.13.9; doctor reports incompatibility. No false environment PASS.
- B: fail-closed Quality Report and Test Lab index; exact CTest registration and Python collection checks. 9 host, 2 Stage13, 24 native registrations; 44 collected Python cases, not additional executions.
- C: existing research_evidence.py extended for metadata intake and HOLD-only model evidence registry; no new model training or admission. Retention and recovery verified as above.
- D: scope guard and read-only metrics inventory. Coverage providers missing/not measured; dead-code and resource evidence not evaluated in this scope. No speculative SDK/runtime tuning.

## Current blocker and exact recovery

Last terminal receipt: [.agent/results/bloomml-q1-post-publication-reconcile-20261212-v1.json](../results/bloomml-q1-post-publication-reconcile-20261212-v1.json): failed before any command, prepare_work protection for dirty workspace with advanced upstream. Daemon 4.20.16, revision 9ab848727149eda5eff8061f28a6d9a5a256283d, idle, binding 815cf40f-8d2a-4e1f-b7cc-c0f4e37b6cb5. Verified installed core.py prepare_work requires upstream target be equal to or ancestor of local HEAD for dirty allow_write continuation. Do not retry identical project task, bypass protection via another branch, reset, clean or stash, alter global agent, or republish.

Operator can explicitly execute the existing guarded reconciliation command locally while the project worker is idle, after confirming no other project writer. Exact immutable task at control commit ed53ea12ff3578df708db3752e151dfb290635eb: [.agent/tasks/bloomml-q1-post-publication-reconcile-20261212-v1.json](../tasks/bloomml-q1-post-publication-reconcile-20261212-v1.json). It verifies all source/scope/UX hashes, backs up exact Q1 bytes and reconciles only already-published paths via fast-forward, preserves UX, verifies report, and writes closeout; if any assertion fails, stop and retain evidence. Do not replay after success. No full test rerun. After successful operator execution, obtain a fresh terminal project-agent read-only verification of the aligned worktree and closeout; no additional publication.

Stop at coordinator review after Q1. No C4, no new research, no hardware work, no UX changes. Outstanding: explicit local reconciliation, exact Python 3.11 reproduction and coverage/resource evidence if coordinator requires full Q1 closure. Published software gate is PASS, not full Q1 CLOSED.
