# SAIF-008: Order Recovery & Reallocation Tool

This project extends my SAIF-007 inventory system to handle short supplier deliveries. When a delivery arrives short, the tool figures out which customer orders can still ship on time by using free stock or reassigning stock from lower-priority orders, and which orders must be delayed.

## How to Build and Run

### Run the Recovery CLI and Generate the HTML Report
```bash
g++ -std=c++17 -Iinclude src/RecoveryEngine.cpp src/RecoveryReportGenerator.cpp src/recovery_main.cpp -o recovery_cli.exe
./recovery_cli.exe data/customer_case.txt DEL-001 A SKU-100 2
```
This loads the customer case, records the short delivery of 2 units instead of 6 at Warehouse A, commits the recovery plan, and writes the report to `reports/recovery_dashboard.html`.

### Run the SAIF-008 Test Suite
```bash
g++ -std=c++17 -Iinclude src/RecoveryEngine.cpp test/recovery_test_runner.cpp -o recovery_tests.exe
./recovery_tests.exe
```

### Run the Original SAIF-007 Tests
```bash
g++ -std=c++17 -Iinclude src/Money.cpp src/Product.cpp src/InventoryManager.cpp src/Transaction.cpp src/TransactionManager.cpp src/StorageManager.cpp src/DecisionEngine.cpp src/ReportGenerator.cpp test/test_runner.cpp -o saif007_tests.exe
./saif007_tests.exe
```

## Project Structure

- `include/RecoveryModels.h` - Data structures for orders, routes, deliveries, and recovery plans.
- `include/RecoveryEngine.h` & `src/RecoveryEngine.cpp` - Core recovery logic, displacement chain, rollback, preview validation, and atomic file saving.
- `include/RecoveryReportGenerator.h` & `src/RecoveryReportGenerator.cpp` - Generates the static HTML and CSS dashboard for the warehouse supervisor.
- `src/recovery_main.cpp` - Command-line entry point that loads fixtures and runs a recovery cycle.
- `data/customer_case.txt` - Input data for the A, B, and C warehouse scenario.
- `test/recovery_test_runner.cpp` - Automated tests covering the customer case and edge cases.
- `DECISION-NOTES.md` - Manual trace of the customer case and design notes.
- `TEST-RESULTS.md` - Expected vs actual results for all test cases.

## Extra Supervisor Feature: Bottleneck Advisor

In the HTML dashboard, I added a Bottleneck Advisor section at the bottom. Whenever an order ends up backordered, it checks why it failed and tells the supervisor what change would save it (for example, how many extra units of route capacity are needed, or how many minutes the dispatch deadline would need to be extended).

- **Who uses it:** The warehouse shift supervisor reviewing delayed orders.
- **What decision it changes:** Instead of just seeing that an order is delayed, the supervisor knows whether booking an extra van or pushing back a carrier pickup time will save the order.
- **How it was tested:** Tested on the A/B/C customer case (where Warehouse C has no inbound route) and in the deadline and route-capacity test cases.
