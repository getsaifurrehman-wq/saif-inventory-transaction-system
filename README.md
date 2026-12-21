# NovaTech Supplies - Inventory & Transaction Management System

A modular C++17 dual-warehouse inventory and transaction management application featuring integer minor-unit pricing, append-only transaction history, atomic warehouse transfers, decision-support advisors, file persistence with recovery, automated testing, and HTML5/CSS3 dashboard reporting.

## Features
- Dual-warehouse tracking (Warehouse A and Warehouse B) for 12+ electronics products.
- Stock status classification based on combined stock (`Out of Stock`, `Low Stock`, `In Stock`) plus warehouse-specific shortage alerts.
- Three transaction types (`STOCK_IN`, `STOCK_OUT`, `TRANSFER`) with unique references, timestamps, and rollback on failure.
- Decision-support engine covering Restocking Priority (Challenge A), Rs. 50,000 Purchasing Plan (Challenge B), Warehouse Transfer Recommendations (Challenge C), Customer Request Advisor (Challenge D), and Custom Budget Purchase Planner (Option C).
- Versioned file storage (`data/novatech_inventory.db`) with atomic temporary-file replacement.
- Direct C++ generation of responsive HTML5/CSS3 dashboard reports (`reports/dashboard.html` and `reports/dashboard.css`) with HTML special-character escaping.

## Directory Structure
- `include/` - Header files (`Money.h`, `Product.h`, `Transaction.h`, `InventoryManager.h`, `TransactionManager.h`, `DecisionEngine.h`, `StorageManager.h`, `ReportGenerator.h`)
- `src/` - C++17 implementation files and console interface (`main.cpp`)
- `tests/` - Automated C++ test suite (`test_runner.cpp`) covering T01-T24, 3 edge cases, and Section 13 exercises
- `data/` - Persistent storage file (`novatech_inventory.db`)
- `reports/` - Generated HTML and CSS dashboard files (`dashboard.html`, `dashboard.css`)

## Compiler Requirements
- C++17 compatible compiler (`g++` 7.0 or newer).

## Compilation & Execution Instructions

### Main Application
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/Money.cpp src/Product.cpp src/Transaction.cpp src/InventoryManager.cpp src/TransactionManager.cpp src/DecisionEngine.cpp src/StorageManager.cpp src/ReportGenerator.cpp src/main.cpp -o novatech_app
./novatech_app
```

### Automated Test Suite
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/Money.cpp src/Product.cpp src/Transaction.cpp src/InventoryManager.cpp src/TransactionManager.cpp src/DecisionEngine.cpp src/StorageManager.cpp src/ReportGenerator.cpp tests/test_runner.cpp -o test_runner
./test_runner
```

## Storage Format
`data/novatech_inventory.db` uses a pipe-delimited (`|`) versioned format (`NOVATECH_DB|1`) with `COUNTS`, `PROD`, `TX`, and `END` integrity markers and backslash escaping (`\\`, `\p`, `\n`, `\r`).

## Known Limitations
- Single-process console execution; concurrent multi-user file locking is not implemented.
- Transaction history is stored in memory alongside file snapshots.
