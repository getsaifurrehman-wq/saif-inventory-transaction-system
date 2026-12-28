# SAIF-008 Test Verification Results

| Test Case | Expected Outcome | Actual Outcome | Status |
| :--- | :--- | :--- | :--- |
| 1. Customer Case (A, B, C) & Row Shuffle | O1 & O2 Safe, O3 Backordered; Free stock A=0, B=0, C=1; shuffled inputs identical | O1 & O2 Safe, O3 Backordered; Free stock A=0, B=0, C=1; shuffled identical | PASS |
| 2. Priority Order Protection | Tier 1 order recovers using Tier 3 stock; Tier 3 backordered | Tier 1 O-HIGH Safe, Tier 3 O-LOW Backordered | PASS |
| 3. Dispatch Deadline Constraint | Stock on 90m route unusable for 60m deadline order | O1 marked Backordered; 0 units moved | PASS |
| 4. Tied Priority & Dispatch Time | Ascending `orderId` (`O-ALPHA` < `O-BETA`) wins tie-breaker | `O-ALPHA` Safe, `O-BETA` Backordered | PASS |
| 5. Shared Route Capacity (2 SKUs) | 4 + 4 = 8 units exceeds route cap 6; order rolls back | O1 Backordered; route used capacity remains 0 | PASS |
| 6. Multi-SKU Partial Rollback | Failing SKU-2 undoes SKU-1 transfer; released stock covers O2 | O1 Backordered; O2 Safe using released stock | PASS |
| 7. 4-Order Cascading Chain | O1 -> O2 -> O3 -> O4 chain resolves O1, O2, O3; O4 backordered | 3 displacements recorded; O1-O3 Safe, O4 Backordered | PASS |
| 8. Idempotency, Stale Preview & Crash Recovery | Duplicate delivery/plan blocked; stale preview rejected; crash preserves pre-crash file | All 10 sub-assertions passed | PASS |
