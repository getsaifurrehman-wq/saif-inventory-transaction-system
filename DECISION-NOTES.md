# SAIF-008 Decision Log & Manual Trace

## 1. Customer Case (A, B, C) Manual Trace
- **Initial State:**
  - Warehouse A: Expected 6, Actual 2, Free 0. Order `O1` (Tier 1, WH A) needs 6 -> Short by 4.
  - Warehouse B: Physical 6, Order `O2` (Tier 2, WH B) reserves 4 -> Free 2.
  - Warehouse C: Physical 3, Order `O3` (Tier 3, WH C) reserves 2 -> Free 1.
  - Routes: `B -> A` (Cap 4, Travel 30m <= 60m), `C -> B` (Cap 2, Travel 20m <= 90m). No inbound route to C.
- **Step-by-Step Resolution:**
  1. `O1` (Rank 1) claims 2 received units at A (shortage 4). Transfers 2 free units from B via `B -> A` (cap 2/4), then displaces 2 reserved units from lower-ranked `O2` via `B -> A` (cap 4/4). `O1` reaches 6/6 (**SAFE**).
  2. `O2` (Rank 2) is now short by 2. Transfers 1 free unit from C via `C -> B` (cap 1/2), then displaces 1 reserved unit from lower-ranked `O3` via `C -> B` (cap 2/2). `O2` reaches 4/4 (**SAFE**).
  3. `O3` (Rank 3) is now short by 1. C has 0 free stock and 0 inbound routes. Under All-or-Nothing rules, `O3` releases its remaining 1 reserved unit and is marked **BACKORDERED**.
- **Final Free Stock:** A = `0`, B = `0`, C = `1`.
- **Consequence of Acting on Lower-Priority Order First:** Processing `O2` or `O3` before `O1` locks stock and route capacity for lower-tier orders, starving Tier 1 `O1` (Priority Inversion).
- **Why the Displacement Chain Must Terminate:** Stock can only be taken from *strictly lower-ranked* orders. Since the order set is finite and rank strictly decreases at every hop (`Rank 1 -> Rank 2 -> Rank 3...`), cycles are impossible and the chain always terminates.

## 2. Architecture Choice vs. Rejected Design
- **Chosen Design (Copy-on-Simulate Preview + State Hash Guard):** `generateRecoveryPreview` clones stock, orders, and routes into an isolated snapshot, computes deterministic transfers/rollbacks, and records a `baselineStateHash`. `commitRecoveryPlan` applies changes atomically only if the live state hash still matches.
- **Rejected Approach (Direct In-Place Mutation with Undo Logs):** Mutating live inventory directly during multi-order cascading displacements makes partial multi-SKU rollbacks error-prone and exposes unapproved intermediate states to the supervisor. Snapshot simulation guarantees zero side effects until explicit commit.

## 3. Additional Supervisor Feature: Bottleneck Advisor
- **Who uses it:** Warehouse Shift Supervisor reviewing backordered orders on the HTML dashboard.
- **What decision it changes:** Instead of just showing "Backordered," it pinpoints the exact constraint (e.g., route capacity deficit or dispatch window shortfall) so the supervisor can authorize an extra shuttle or extend a carrier cutoff.
- **How it was tested:** Verified against Customer Case (`O3` flagged for missing inbound lane) and deadline/capacity test fixtures in `recovery_test_runner.cpp`.
