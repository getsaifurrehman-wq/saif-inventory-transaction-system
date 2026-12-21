# Verification & Automated Test Results

## Automated Test Suite Summary
- Test Runner: `tests/test_runner.cpp`
- Result: 28 passed, 0 failed (exit code 0)

## Mandatory Verification Scenarios (T01 - T24)

| Test ID | Scenario | Input | Expected Result | Actual Result | Status | Corrective Action |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| T01 | Add a valid product | Product P01 (A=18, B=7, min=10) | Product added to catalog | Added and retrievable | Pass | None |
| T02 | Reject duplicate product ID | Second product with ID P01 | Rejected; catalog size remains 1 | Rejected cleanly | Pass | None |
| T03 | Search existing product | ID `P01` and keyword `key` | Returns Keyboard record | Returned matching record | Pass | None |
| T04 | Search nonexistent product | ID `P999` and keyword `Nonexistent` | Returns empty / not found | Handled without error | Pass | None |
| T05 | Add stock | Stock In +5 on P01 WH-A | WH-A increases from 18 to 23 | WH-A updated to 23 | Pass | None |
| T06 | Remove stock | Stock Out -3 on P01 WH-B | WH-B decreases from 7 to 4 | WH-B updated to 4 | Pass | None |
| T07 | Reject excessive removal | Stock Out -10 on P01 WH-B (avail 4) | Rejected; WH-B stays 4 | Rejected; WH-B = 4 | Pass | None |
| T08 | Reject negative quantity | Stock In -4 on P01 WH-A | Rejected with error message | Rejected cleanly | Pass | None |
| T09 | Reject zero quantity | Stock Out 0 on P01 WH-A | Rejected with error message | Rejected cleanly | Pass | None |
| T10 | Classify out-of-stock | Product P02 (A=0, B=0, min=8) | Classified as Out of Stock | Out of Stock | Pass | None |
| T11 | Classify low-stock | Product P03 (A=2, B=3, min=6) | Classified as Low Stock | Low Stock | Pass | None |
| T12 | Classify at threshold | Product P04 (A=5, B=5, min=10) | Classified as In Stock | In Stock | Pass | None |
| T13 | Calculate inventory value | 4 products with known quantities | Exact minor-unit valuation | Matches Rs. 103,500.00 | Pass | None |
| T14 | Transfer stock successfully | 6 Keyboards from WH-A (18) to WH-B (7) | WH-A=12, WH-B=13 | WH-A=12, WH-B=13 | Pass | None |
| T15 | Reject invalid transfer | 8 USB-C Docks from WH-A (0) to WH-B (9) | Rejected due to 0 stock in WH-A | Rejected cleanly | Pass | None |
| T16 | Preserve stock after failed transfer | Inspect USB-C Dock after T15 | WH-A=0, WH-B=9 unchanged | WH-A=0, WH-B=9 | Pass | None |
| T17 | Save and reload inventory | Save to file and reload into new manager | All products restored accurately | 2 products restored | Pass | None |
| T18 | Handle damaged data | Load truncated/malformed `PROD` record | Load fails with error; no overwrite | Rejected with diagnostic | Pass | None |
| T19 | Generate accurate HTML report | Product name `Cable <A&B>` | HTML generated with `&lt;A&amp;B&gt;` | Escaped safely in HTML | Pass | None |
| T20 | Restocking recommendations | Catalog with out-of-stock P02 | Out-of-stock P02 ranked #1 | P02 ranked #1 | Pass | None |
| T21 | Keep purchases within budget | Rs. 50,000 budget on Challenge B items | Total cost <= Rs. 50,000 | Within budget, >=0 left | Pass | None |
| T22 | Prevent duplicate TX references | Reuse existing reference `REF-05` | Rejected as duplicate reference | Rejected cleanly | Pass | None |
| T23 | Handle non-numeric input | Parse `"abc"` and `"12.345"` | Rejected without crash | Rejected cleanly | Pass | None |
| T24 | Preserve TX history on restart | Reload database after transfer TR-14 | Transaction TR-14 preserved | TR-14 present in log | Pass | None |

## Additional Independent Edge Cases (EC01 - EC03)

| Test ID | Edge Case | Input | Expected Result | Actual Result | Status | Corrective Action |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| EC01 | Same-warehouse transfer | Transfer 2 units WH-A -> WH-A | Rejected | Rejected cleanly | Pass | None |
| EC02 | Monetary multiplication overflow | `INT64_MAX / 2 * 3` | Overflow detected (`false`) | Overflow prevented | Pass | None |
| EC03 | Balanced minimum distribution | Webcam WH-A=5, WH-B=5, min=10 | No unnecessary transfer suggested | Empty transfer list | Pass | None |

## Section 13 Independent Logical Exercises

### Exercise 1 — Trace the Transactions (Starting Stock = 10)
1. Remove 4 units -> Succeeds (Stock = 6)
2. Add 3 units -> Succeeds (Stock = 9)
3. Remove 9 units -> Succeeds (Stock = 0)
4. Remove 2 units -> Fails (Stock remains 0; insufficient stock)
5. Add 5 units -> Succeeds (Stock = 5)
- Final stock quantity: **5 units**
- Number of successful transactions: **4** (verified via automated test `EX01`).

### Exercise 2 — Logical Error Analysis
- Code: `int stock = 5; int requested = -3; if (requested <= stock) { stock = stock - requested; }`
- Resulting `stock`: **8** (`5 - (-3) = 8`).
- Why incorrect: Subtracting a negative removal request increases inventory instead of rejecting invalid input.
- Required check: Validate `requested > 0` before checking `requested <= stock`.

### Exercise 3 — Data Structure Comparison (500 Products)
- Approach 1 (`std::unordered_map<std::string, Product>` + `std::vector<std::string>`): `O(1)` average lookup and update by product ID, low memory overhead, simple maintenance.
- Approach 2 (`std::vector<Product>`): `O(N)` linear scan for every ID lookup and update, minimal memory overhead, slower as catalog grows.
- Selected: `std::unordered_map` paired with an insertion-order `std::vector<std::string>` for `O(1)` lookups/updates while preserving display order.
