# BloomML P1 — publication PASS, local reconciliation pending

## Verdict
P1 implementation and exact-source publication PASS. Published backend ready for scoped hardware qualification preparation; final managed-workspace reconciliation/verification remains pending. Do not start C4 autonomously.

- Base main: 76789f7b6676e9bc0a956f94d3add1686cf39005.
- Published main: 81cf25415bd0c06944dce78d0bb80c9bcf7860ef, exactly 16 scoped paths, independently confirmed by GitHub compare.
- [P1.1](../results/bloomml-p1-neutral-preview-20261212-v1.json), [P1.2](../results/bloomml-p1-diagnostics-docs-20261212-v1.json), [publication terminal receipt](../results/bloomml-p1-publication-20261212-v2.json) done/0. Publication through normal hooks, 16/16 software stages PASS, 856 pytest PASS/7 SKIP, 207 frontend, 77 host CTest, 9 display, two Stage28D suites; two additional exact-source cJSON host suites PASS including affected legacy decoder/neutral matrix and P1 integration. 78 UX paths byte-identical after publication. No hardware or FINAL.
- Q1 accepted residuals unchanged (Python contract 3.11, actual 3.13.9; coverage and device resources not measured). No Q2.
- P1 reuses C2, M03–M06, existing selector, equipment and goal diagnostics, single activation transaction/journal. Tests prove neutral minimal/partial/full preparation, separate structural/board/feasibility evidence, actual parser and journal against fake NVS API, refusal of closed activation, simulated verified apply/rollback and no auto-apply after reboot. Native neutral durable format, physical admission, authenticated live endpoint, device resource and real NVS qualification remain C4 work. [C4 boundary](https://github.com/MichalMatu/bloomml/blob/81cf25415bd0c06944dce78d0bb80c9bcf7860ef/docs/P1_BACKEND_INTEGRATION.md).
- C3d CLOSED_SCOPED / QUALIFICATION HOLD, no new experiments, Rule authoritative, ML Shadow, H1 PARTIAL, H2/H3 NOT ADMITTED, IPO CLOSED. No UX modifications or flash.

## Reconciliation
Publication task retained original dirty managed checkout in place; terminal note reports unpublished workspace changes. Same daemon version and revision as the Q1 verified upstream-advanced dirty-checkout preflight protection. Do not enqueue an identical blocked task or bypass protection, do not reset/clean/stash, and do not republish. Operator executes the pinned [guarded script](https://github.com/MichalMatu/bloomml/blob/c3424350ed53b40a67be90ddde1857149063808a/.agent/handoffs/P1_RECONCILE_LOCAL_2026-12-12.sh) only with worker idle and no competing writer. It verifies all source/UX/report/lab hashes, backs up exact P1 bytes, fast-forwards only the already-published scope, preserves all UX, retains receipts and prints P1_POST_RECONCILE_PASS. Stop on any failed assertion and retain evidence. Then independent Local Agent verification without repeating tests. 

## Evidence
Report SHA256 811603757f27680d123d96ad425f462fa24068d29703915ed47ab805165e95dc; exact lab receipt SHA256 31ec98a34ae2c2131f8c3335020406c8003d672232ed2b0467867d67e8e9c9e1; manifest SHA256 59d66b55c2936b19aca0a41c3aa6e35d7775c3d4e3fe0454cb9355a003528b3d; post-format scope SHA256 95a35cf276a92308e33efb98cc43777cdb82ffe048a02ed7bfae77f3a5a3a1ad. Full reports are retained locally under build/bloomml-p1-publication-20261212-v1. No repeated test runs needed.

Next: operator reconciliation, independent verification, stop for coordinator review before C4.
