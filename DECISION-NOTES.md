# Design & Decision Notes (NovaTech Supplies)

## 1. System Architecture & Workflow Flowchart
`Startup -> Check data/novatech_inventory.db -> [Exists?] -> Yes: Validate & Load (Halt if damaged) / No: Seed 12 Products & Save -> Main Menu (1-19) -> Validate Input -> Execute Operation -> Persist via .tmp Atomic Replace (Rollback memory on write failure) -> Repeat until Save & Exit`

## 2. Data Structure Selection
Products are stored in `std::unordered_map<std::string, Product>` for average `O(1)` lookup and updates by product ID, alongside `std::vector<std::string>` to maintain deterministic display order. Transactions are stored in an append-only `std::vector<Transaction>` with an `std::unordered_set<std::string>` enforcing unique references in `O(1)` average time.

## 3. Financial Precision Strategy
All prices are stored in 64-bit integer minor units (`int64_t` paisa, e.g., Rs. 1,200.50 = `120050`). This avoids binary floating-point rounding inaccuracies in multi-item valuations, and `Money::safeAdd` / `Money::safeMultiply` prevent integer overflow.

## 4. Restocking Priority Strategy (Challenge A)
Products are scored by urgency: Out-of-stock products (`0` units) receive base score `1000`, low-stock products receive `500 + deficit_percentage`, and warehouse-imbalanced items receive `200`, with `+50` added if either warehouse is below half the minimum threshold. Ties are broken by lower unit replacement cost first.
- Alternative considered: Sorting strictly by highest unit price or total value. Rejected because high-cost items would consume the entire replenishment budget while leaving multiple essential low-cost peripherals out of stock.

## 5. Limited Purchasing Budget Strategy (Challenge B - Rs. 50,000)
With Rs. 50,000, the greedy urgency-first + lower-cost tie-breaker prioritises replenishing the out-of-stock Keyboard (`6 x Rs. 2,500 = Rs. 15,000`), followed by Mouse (`8 x Rs. 1,200 = Rs. 9,600`), USB Hub (`5 x Rs. 900 = Rs. 4,500`), Headset (`3 x Rs. 3,500 = Rs. 10,500`), and 0-1 Monitor depending on remaining funds—restoring multiple product lines rather than spending Rs. 36,000 on two Monitors alone.

## 6. Warehouse Transfer Decisions (Challenge C)
Transfers are recommended only when one warehouse is below its per-warehouse minimum (`ceil(minThreshold / 2)`) and the other warehouse holds surplus above its own minimum (`surplus = senderQty - perWhMin`). For Webcam (`Warehouse A = 5`, `Warehouse B = 5`, `min = 5` per warehouse), neither warehouse has surplus above 5, so internal transfer cannot resolve a shortage without external purchasing.

## 7. Customer Request Decision (Challenge D)
When a customer requests 7 units from Warehouse A (`A = 4`, `B = 10`, `min = 6` per warehouse), direct fulfilment from A fails (`4 < 7`). Warehouse B has `4` surplus units above its minimum of `6` (`10 - 6 = 4`). Transferring `3` units from B to A keeps B at `7` (`>= 6`) and allows A to fulfil all `7` units. Limitation: Warehouse A drops to `0` units immediately after dispatch and requires inter-warehouse transit time.

## 8. Creative Feature (Section 8 - Option C: Custom Purchase Planning)
Implemented Menu Option 19 (`Custom Budget Purchase Planner`), allowing purchasing managers to enter any custom budget and receive an itemized, non-destructive purchasing proposal with estimated cost and remaining balance.

## 9. Revised Decision During Development
Initially considered storing decimal prices as `double`, but revised the design to `int64_t` minor units (`Money` class) before implementing valuation metrics to eliminate floating-point rounding drift.

## 10. AI Assistance Disclosure
In accordance with Section 17, conceptual explanations and structural guidance were consulted during development; all modules, tests, Git exercises, and reports were compiled, executed, and verified independently.
