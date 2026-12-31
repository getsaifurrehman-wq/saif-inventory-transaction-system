# SAIF-009 Checkpoint A: Technical Analysis and System Design

## 1. Continuity and Baseline Integration (Section 1)
- **Starting Commit:** `b7b1004a99b9c5e71135931948fbf895223aef59` (branch `saif-008-recovery`).
- **Working Branch:** `saif-009-engine`.
- **Baseline Verification:** Both legacy `test_runner.cpp` (SAIF-007) and `recovery_test_runner.cpp` (SAIF-008, 26 assertions) compile and pass with zero regressions.
- **Integration Strategy:**
  - SAIF-007 (`Product`, `InventoryManager`, `TransactionManager`, `StorageManager`) remains untouched so immediate two-warehouse reservations, catalog checks, and append-only legacy journal validation work identically.
  - SAIF-008 (`RecoveryEngine`) remains intact for immediate short-delivery recovery.
  - SAIF-009 introduces a dedicated temporal rule and forensic engine (`TemporalLedgerEngine` + `RuleInterpreter` + `ForensicReconstructor`) that bridges SAIF-007/008 states without altering existing immediate-reserve semantics (where insufficient stock causes immediate rejection with zero side effects).

## 2. Extended Operational State and State Identity (Section 2)

### 2.1 State Components
An operational state $S_t$ at effective slot $t$ consists of:
1. **Stock Lots (`StockLot`):** `(lotId, productId, warehouseId, physicalQty, reservedQty, expirySlot, qualityStatus [ELIGIBLE | QUARANTINED | EXPIRED])`.
2. **Lot-Level Reservations (`LotReservation`):** `(reservationId, demandId, customerId, warehouseId, productId, lotId, qty, status [ACTIVE | SHIPPED | RELEASED | UNFULFILLABLE])`.
3. **Pending Demands (`PendingDemand`):** `(demandId, type [CUSTOMER | PRODUCTION], customerId, productId, qty, preferredWarehouse, allowBothWarehouses, createdSlot, deadlineSlot, priorityTier, status [PENDING | PARTIAL_BLOCKED | ALLOCATED | COMPLETED | CANCELLED])`.
4. **Production Operations (`ProductionOp`):** `(opId, demandId, warehouseId, recipeId, inputsConsumedByLot, outputsProducedByLot, startSlot, completionSlot, resourceId, status [SCHEDULED | RUNNING | COMPLETED | INTERRUPTED])`.
5. **Resource Capacities (`ResourceSlot`):** `(resourceId, warehouseId, totalCapacity, allocatedCapacity, scheduledReleasesBySlot)`.
6. **Dual-Chronology Event Journal (`LedgerEvent`):** `(eventId, revision, recordingTime, effectiveSlot, type, payload, causalParentEventId, ruleVersionId, immutablePhysical)`.
7. **Rule Versions (`RuleVersionInterval`):** `(versionId, startSlot, endSlot, typedRuleDefinitions)`.
8. **Observed Checkpoints (`Checkpoint`):** `(checkpointId, recordingCutoff, effectiveSlot, expectedStockHash, expectedObligations)`.
9. **Rejections & Unresolved Obligations (`RejectionRecord`):** `(rejectionId, triggerEventId, ruleId, reason, timestamp)`.

### 2.2 State Identity, Equivalence, and Counterexample
- **State Identity Hash (`computeCanonicalStateHash`):** Includes canonical sorted representations of all active lots (including expiry and quality), lot-level reservations, pending demands, scheduled/running production ops, resource allocations, active rule version, and unresolved obligations.
- **What Can Safely Be Omitted:** Non-executable display metadata (`migration_notes`, `operator_comment`, `legacy_report_instructions`, `supervisor_note`) and presentation ordering of independent map entries.
- **Counterexample Where Physical Balance Equivalence Fails:**
  - *History H1:* Warehouse A has 10 units of Keyboard in `LOT-1` (expires at slot 10), 0 reserved.
  - *History H2:* Warehouse A has 10 units of Keyboard in `LOT-2` (expires at slot 4), 10 reserved for Order R1 shipping at slot 6.
  - Both H1 and H2 have identical physical balance (`Keyboard @ A = 10`). However, at slot 5, H1 still has 10 eligible units available for new orders, whereas H2's `LOT-2` expires at slot 4 (`R04`), invalidating R1's reservation and leaving 0 shippable units. Comparing only physical quantities would falsely treat H1 and H2 as identical.

## 3. Mandatory Rule Contracts (R01-R10) and Policy Comparison (Section 3)

### 3.1 R02 Custom Demand-Priority Policy Comparison
- **Policy A (Pure Arrival Order / FIFO):** Activates whichever pending demand arrived first (`createdSlot` ascending). *Weakness:* A low-priority customer order sitting in queue can starve a critical production chain needed to unblock multiple downstream shipments.
- **Policy B (Chosen — Slack-Aware Tiered Priority Policy):** Ranks blocked demands by:
  1. `priorityTier` ascending (1 = Critical/Production Unblocker, 2 = Standard Customer, 3 = Low).
  2. `deadlineSlack = deadlineSlot - effectiveSlot` ascending (most urgent deadline first).
  3. `createdSlot` ascending (earlier arrival wins).
  4. `demandId` lexicographical ascending (deterministic tie-breaker).
  - *Why Chosen:* Prevents deadline misses and production starvation while remaining 100% deterministic across restarts because all four keys are persisted in the canonical state.

### 3.2 Execution Contracts for R01-R10
- **R01 (Atomic Compound Allocation):** Pre-validates all required `(product, qty, eligible lot, allowed warehouse)` lines for a demand. If any line is short, aborts with zero state mutation. On success, creates `LotReservation` records bound to exact lots.
- **R02 (Delayed Activation):** Keeps unsatisfied demands in `PENDING` state. On every receipt, return, release, or production completion, evaluates pending demands in Policy B order.
- **R03 (Recursive Production Chains):** Consumes allocated input lots (`Conservation: sum(inputs) == recipe.inputs`), reserves production resource, schedules completion at `startSlot + duration`, and upon completion mints output lot (`quality = ELIGIBLE`), releases resource, and triggers downstream `R02` activation.
- **R04 (Temporal Product Validity):** Runs at the start of every slot *before* explicit events. Marks lots with `expirySlot <= currentSlot` as `EXPIRED`, releases active reservations on expired lots, and marks affected demands unfulfillable/re-queued. Customer returns check `returnedQty <= shippedQty - alreadyReturnedQty`, inherit original lot's `expirySlot`, and set `QUARANTINED` if expired or flagged.
- **R05 (Cascading Cancellation):** Cancelling a `PENDING` or `ACTIVE` reservation releases its lots and re-triggers `R02`. Completed shipments or production completions are immutable physical facts; reversing them requires an explicit `RETURN` or `COMPENSATING` event.
- **R06 (Dual Chronology):** Queries at `recordingCutoff = C` filter out all events/revisions with `recordingTime > C`. Future corrections never leak into past cutoff evaluations.
- **R07 (Historical Correction & Replay):** Finds earliest `effectiveSlot` affected by an authorized revision, rolls back derived state to that slot, and replays all events forward. If replay causes any recorded `immutablePhysical` shipment or production completion to lack eligible stock, the correction is **rejected** and original state is preserved.
- **R08 (Generated-Event Identity):** Every generated effect derives ID `SHA/FNV(causeEventId + ":" + ruleId + ":" + ruleVersion + ":" + instanceIndex)`. Duplicate IDs within a branch are idempotently skipped; branch state maps are isolated per search candidate.
- **R09 (Rule-Version Awareness):** Evaluates slot `t` using the rule contract active at `[startSlot, endSlot]` containing `t`. Supports `V1`, `V2`, and `V3` rule configurations within a single dataset without rewriting historical outcomes.
- **R10 (Recursion & Convergence):** Tracks visited canonical state hashes within a slot (`visitedSlotStates`) and enforces `MAX_GENERATED_EVENTS_PER_SLOT` and `MAX_RECURSION_DEPTH`. Distinguishes progressing chains, blocked obligations, duplicate-state cycles (`CYCLE_DETECTED`), and horizon exhaustion (`UNKNOWN`).

## 4. Eight Original Custom Rules (C01-C08) (Section 4)

Four rules (`C01`, `C02`, `C04`, `C06`) are externally configurable via `data/custom_rules.cfg` without recompiling the C++ engine.

1. **C01 — Near-Expiry Priority Promotion (Configurable)**
   - *Purpose:* Automatically promotes pending customer demands to `priorityTier = 1` when eligible stock for that product will expire within `nearExpiryThresholdSlots` (default: 2 slots), preventing wastage.
   - *State Transition:* If `exists lot with (lot.expirySlot - t <= threshold)` and `demand.status == PENDING` -> `demand.priorityTier = 1`, triggers `R02`.
   - *Interaction:* Modifies eligibility/priority for `R02` and preempts `R04` expiry loss.
   - *Counterexample:* Without C01, a Tier 3 order waits while Tier 1 future production holds newer stock, letting the short-dated lot expire unused at slot `t + 1`.

2. **C02 — Deferred Cold-Chain / High-Value Quarantine Release (Configurable)**
   - *Purpose:* When a customer return arrives (`R04`), places the returned lot into `QUARANTINED` state and schedules a delayed inspection release event at `t + inspectionDelaySlots` (default: 2 slots).
   - *State Transition:* `RETURN(qty)` -> `lot.quality = QUARANTINED`, schedules `INSPECT_RELEASE(lot, t + delay)`. At `t + delay`, `lot.quality = ELIGIBLE` and triggers `R02`.
   - *Interaction:* Consumes `R04` return output and feeds future `R02`/`R03` activation.
   - *Counterexample:* Releasing returned stock immediately allows defective returns to enter a production recipe (`R03`) before quality verification.

3. **C03 — Absence-Triggered Safety Replenishment Alert (Negative Prerequisite)**
   - *Purpose:* Fires only when eligible stock of a critical product drops below `minSafetyStock` AND **no** active `PRODUCTION_OP` or scheduled receipt exists for that product within the next `lookaheadSlots`.
   - *State Transition:* If `eligibleStock(p) < minSafety` and `NOT exists(activeProduction(p) OR scheduledReceipt(p))` -> emits `REPLENISHMENT_OBLIGATION(p)`.
   - *Interaction:* Depends on absence of `R03` production ops; feeds checkpoint obligation verification.
   - *Counterexample:* A simple threshold rule without negative prerequisite triggers duplicate emergency orders even when a production batch is already finishing in the next slot.

4. **C04 — Interval-Based Peak-Slot Freeze on Non-Urgent Transfers (Configurable)**
   - *Purpose:* During defined peak congestion intervals `[freezeStartSlot, freezeEndSlot]`, alters `R01`/`R02` cross-warehouse allocation behavior so cross-warehouse transfers are blocked for `priorityTier > 1`.
   - *State Transition:* For `t in [freezeStart, freezeEnd]`, `allowCrossWarehouse(demand)` becomes `false` unless `demand.priorityTier == 1`.
   - *Interaction:* Dynamically alters `R01` and `R02` behavior during a specific time interval.
   - *Counterexample:* Allowing low-priority cross-warehouse transfers during peak dock congestion starves Tier 1 production transfers.

5. **C05 — Evidence-Driven Lot Re-Allocation (Reconsideration Rule)**
   - *Purpose:* When a quality audit downgrade (`LOT_DOWNGRADE`) or late correction (`R07`) invalidates a lot already assigned to a higher-priority reservation, forces previously accepted lower-priority allocations on healthy lots to be reconsidered and reassigned to protect the higher-priority demand.
   - *State Transition:* `LOT_DOWNGRADE(lotL)` -> revokes `resHigh` on `lotL`, revokes `resLow` on healthy `lotH`, reassigns `lotH` to `resHigh`, re-queues `demandLow` in `R02`.
   - *Interaction:* Forces reconsideration of prior `R01`/`R02` commitments and interacts with `R05`/`R07`.
   - *Counterexample:* Simply marking `resHigh` unfulfillable leaves a Tier 1 order failed while a Tier 3 order ships using healthy stock.

6. **C06 — Cross-Warehouse Kit Balancing Rule (Configurable)**
   - *Purpose:* Evaluates multi-product kit assemblies across both Warehouse A and Warehouse B simultaneously; if Warehouse A has excess Keyboards (`>= kitBatchQty`) and Warehouse B has Packaging Units, triggers an atomic paired cross-warehouse consolidation transfer so `R03` production can start.
   - *State Transition:* `stock(A, Keyboard) >= 4 AND stock(B, Packaging) >= 1` -> atomically transfers `Packaging` B->A (or `Keyboards` A->B) and activates `R03`.
   - *Interaction:* Spans both warehouses and multiple products; directly enables `R01` and `R03`.
   - *Counterexample:* Single-product rules fail when components sit split across two warehouses and neither warehouse alone satisfies the recipe.

7. **C07 — Cycle-Inducing Scrap Recovery & Loop Breaker**
   - *Purpose:* Attempting to recover a rejected/scrapped kit by disassembling it back into raw components (`Kit -> Keyboard + Packaging`), which immediately re-triggers `R03` kit assembly (`Keyboard + Packaging -> Kit`) in the same slot, creating a genuine cycle (`C07 -> R03 -> C07`).
   - *Detection & Resolution:* `R10` detects the repeated canonical state hash / cycle signature `(C07 -> R03 -> C07)`, halts recursion, marks the disassembled lot `SCRAP_LOCKED` for the remainder of slot `t`, and logs `CYCLE_RESOLVED`.
   - *Interaction:* Directly interacts with `R03` and `R10` cycle detector.
   - *Counterexample:* Without cycle detection, disassembly and assembly loop infinitely until stack overflow or timeout.

8. **C08 — Terminal Output Feedback Loop (Re-Evaluation Cascade)**
   - *Purpose:* When a terminal production output (`R03`) completes, it upgrades warehouse capability/unlocks a bundled tier discount rebate lot, feeding back into starting eligibility conditions (`C01`/`R02`) and requiring the entire affected pending demand chain to be re-evaluated from highest rank.
   - *State Transition:* `PROD_COMPLETE(terminalProduct)` -> updates `unlockedTierCredit` & `eligibleStock`, sets `reEvaluateAllPending = true`, re-runs `R02 -> R01 -> R03`.
   - *Interaction:* Feeds back into `R02` and `C01` starting conditions.
   - *Counterexample:* Evaluating only newly arrived demands ignores previously blocked orders that become eligible after terminal feedback.

## 5. Rule Interaction Matrix and Causal Flow

| Source Rule | R01 | R02 | R03 | R04 | R05 | R07 | R10 | C01-C08 |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **R01 (Compound Alloc)** | - | Consumes | Enables | Checked | Reversed by | Replayed | Bounded | Filtered by C04 |
| **R02 (Delayed Act)** | Invokes | - | Triggers | Blocked by | Triggered by | Replayed | Bounded | Re-ranked by C01/C08 |
| **R03 (Production)** | Uses | Feeds | Chains | Expiry check | Immutable done | Validated | Cycle w/ C07 | Enabled by C06 |
| **R04 (Validity/Expiry)** | Invalidates | Re-queues | Blocks | - | Releases | Replayed | - | Feeds C02 |
| **R05 (Cancellation)** | Releases | Triggers | Stops pending | - | - | Replayed | Bounded | Triggers C05 |
| **R07 (Replay)** | Rebuilds | Rebuilds | Rebuilds | Rebuilds | Rebuilds | - | Bounded | Rebuilds all |

### Causal Execution Order Within Slot `t`
`[Slot Start t]` -> `1. Scheduled Completions (R03, C02)` -> `2. Expirations & Validity (R04)` -> `3. Explicit Events (Receipts, Demands, Cancels, Corrections R07)` -> `4. Recursive Rule Loop (C01..C08 -> R02 -> R01 -> R03 -> R05) guarded by R08 & R10` -> `[Slot End / Checkpoint]`.

## 6. System Invariants
1. **Non-Negative Lot Balance:** For every lot $L$, $0 \le L.\text{reservedQty} \le L.\text{physicalQty}$.
2. **Recipe Mass Conservation:** Every production op $P$ consumes exact recipe input quantities and produces exact recipe output quantities; no unrecorded stock adjustments exist.
3. **Immutable Past Physical Actions:** Any `SHIPMENT` or `PRODUCTION_COMPLETE` recorded prior to a revision remains valid under the active rule version at its `effectiveSlot`, or the revision is rejected (`R07`).
4. **No Future Leakage:** Querying at `recordingCutoff = C` produces identical state regardless of events recorded at `recordingTime > C` (`R06`).
5. **Deterministic Idempotency:** Replaying an already committed `eventId` or `generatedEventId` produces zero duplicate stock, reservations, or obligations (`R08`).
