#include "DecisionEngine.h"
#include "InventoryManager.h"
#include "Money.h"
#include "ReportGenerator.h"
#include "StorageManager.h"
#include "TransactionManager.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

const std::string DB_FILE = "data/novatech_inventory.db";
const std::string HTML_FILE = "reports/dashboard.html";
const std::string CSS_FILE = "reports/dashboard.css";

bool readLineSafe(const std::string& prompt, std::string& out) {
    std::cout << prompt;
    return static_cast<bool>(std::getline(std::cin, out));
}

bool readIntSafe(const std::string& prompt, int& out, bool& eof) {
    std::string line;
    if (!readLineSafe(prompt, line)) {
        eof = true;
        return false;
    }
    std::istringstream iss(line);
    char extra;
    if (!(iss >> out) || (iss >> extra)) {
        std::cout << "Invalid numeric input. Please enter a valid whole number.\n";
        return false;
    }
    return true;
}

bool readWarehouseSafe(const std::string& prompt, Warehouse& outWh, bool& eof) {
    std::string line;
    if (!readLineSafe(prompt, line)) {
        eof = true;
        return false;
    }
    if (!Product::stringToWarehouse(line, outWh) || outWh == Warehouse::None) {
        std::cout << "Invalid warehouse selection. Enter A or B.\n";
        return false;
    }
    return true;
}

bool persistWithRollback(const InventoryManager& inv,
                         const TransactionManager& txMgr,
                         const InventoryManager& backupInv,
                         const TransactionManager& backupTxMgr,
                         InventoryManager& liveInv,
                         TransactionManager& liveTxMgr) {
    std::string err;
    if (!StorageManager::saveState(DB_FILE, inv, txMgr, err)) {
        liveInv = backupInv;
        liveTxMgr = backupTxMgr;
        std::cout << "Save failed (" << err << "). Previous valid state preserved.\n";
        return false;
    }
    return true;
}

void printProducts(const std::vector<Product>& list) {
    if (list.empty()) {
        std::cout << "No matching products found.\n";
        return;
    }
    std::cout << "\n" << std::left
              << std::setw(10) << "ID"
              << std::setw(22) << "Name"
              << std::setw(15) << "Category"
              << std::setw(13) << "Price (Rs)"
              << std::setw(8) << "WH-A"
              << std::setw(8) << "WH-B"
              << std::setw(8) << "Total"
              << std::setw(8) << "Min"
              << "Status\n";
    std::cout << std::string(106, '-') << "\n";
    for (const auto& p : list) {
        std::cout << std::left
                  << std::setw(10) << p.getId()
                  << std::setw(22) << p.getName().substr(0, 21)
                  << std::setw(15) << p.getCategory().substr(0, 14)
                  << std::setw(13) << Money::formatMinorUnits(p.getUnitPriceMinor())
                  << std::setw(8) << p.getWarehouseAQty()
                  << std::setw(8) << p.getWarehouseBQty()
                  << std::setw(8) << p.getTotalQty()
                  << std::setw(8) << p.getMinThreshold()
                  << p.getStockStatusString() << "\n";
    }
}

void printTransactions(const std::vector<Transaction>& txs) {
    if (txs.empty()) {
        std::cout << "No transactions recorded yet.\n";
        return;
    }
    std::cout << "\n" << std::left
              << std::setw(11) << "Ref"
              << std::setw(10) << "ProdID"
              << std::setw(11) << "Type"
              << std::setw(6) << "Qty"
              << std::setw(13) << "From"
              << std::setw(13) << "To"
              << std::setw(11) << "Prev(A/B)"
              << std::setw(11) << "New(A/B)"
              << "Timestamp\n";
    std::cout << std::string(106, '-') << "\n";
    for (const auto& tx : txs) {
        std::string prevStr = std::to_string(tx.getPrevQtyA()) + "/" + std::to_string(tx.getPrevQtyB());
        std::string newStr = std::to_string(tx.getUpdatedQtyA()) + "/" + std::to_string(tx.getUpdatedQtyB());
        std::cout << std::left
                  << std::setw(11) << tx.getReference()
                  << std::setw(10) << tx.getProductId()
                  << std::setw(11) << tx.getTypeString()
                  << std::setw(6) << tx.getQuantity()
                  << std::setw(13) << Product::warehouseToString(tx.getSourceWarehouse())
                  << std::setw(13) << Product::warehouseToString(tx.getDestWarehouse())
                  << std::setw(11) << prevStr
                  << std::setw(11) << newStr
                  << tx.getTimestamp() << "\n";
    }
}

void printPurchasePlan(const PurchasePlan& plan) {
    std::cout << "\n--- Purchasing Recommendation Plan ---\n"
              << "Available Budget: Rs. " << Money::formatMinorUnits(plan.budgetMinor) << "\n"
              << "Strategy: " << plan.strategyExplanation << "\n\n";
    if (plan.items.empty()) {
        std::cout << "No affordable urgent restock items within the specified budget.\n";
    } else {
        std::cout << std::left
                  << std::setw(10) << "ID"
                  << std::setw(22) << "Product"
                  << std::setw(8) << "BuyQty"
                  << std::setw(14) << "Unit Cost"
                  << std::setw(14) << "Total Cost"
                  << "Reasoning\n";
        std::cout << std::string(100, '-') << "\n";
        for (const auto& item : plan.items) {
            std::cout << std::left
                      << std::setw(10) << item.productId
                      << std::setw(22) << item.productName.substr(0, 21)
                      << std::setw(8) << item.recommendedQty
                      << std::setw(14) << Money::formatMinorUnits(item.unitCostMinor)
                      << std::setw(14) << Money::formatMinorUnits(item.totalCostMinor)
                      << item.reason << "\n";
        }
    }
    std::cout << "\nEstimated Purchase Cost: Rs. " << Money::formatMinorUnits(plan.totalEstimatedCostMinor) << "\n"
              << "Remaining Budget:        Rs. " << Money::formatMinorUnits(plan.remainingBudgetMinor) << "\n";
}

void seedFictionalCatalog(InventoryManager& inv) {
    std::string err;
    inv.addProduct(Product("NT-101", "Mechanical Keyboard", "Peripherals", 250000, 18, 7, 10), err);
    inv.addProduct(Product("NT-102", "24-Inch IPS Monitor", "Displays", 1800000, 4, 12, 8), err);
    inv.addProduct(Product("NT-103", "USB-C Multiport Dock", "Accessories", 450000, 0, 9, 8), err);
    inv.addProduct(Product("NT-104", "Wireless Optical Mouse", "Peripherals", 120000, 1, 1, 10), err);
    inv.addProduct(Product("NT-105", "4-Port USB 3.0 Hub", "Accessories", 90000, 2, 1, 8), err);
    inv.addProduct(Product("NT-106", "Noise-Cancel Headset", "Audio", 350000, 1, 1, 5), err);
    inv.addProduct(Product("NT-107", "1080p HD Webcam", "Peripherals", 320000, 5, 5, 10), err);
    inv.addProduct(Product("NT-108", "1TB NVMe External SSD", "Storage", 1450000, 6, 4, 6), err);
    inv.addProduct(Product("NT-109", "65W GaN Fast Charger", "Power", 280000, 0, 0, 6), err);
    inv.addProduct(Product("NT-110", "Wi-Fi 6 Dual Router", "Networking", 950000, 3, 2, 6), err);
    inv.addProduct(Product("NT-111", "HDMI 2.1 Braided Cable", "Cables", 65000, 15, 12, 10), err);
    inv.addProduct(Product("NT-112", "Laptop Cooling Stand", "Accessories", 210000, 2, 0, 5), err);
}

}

int main() {
    InventoryManager inventory;
    TransactionManager txManager;

    std::ifstream check(DB_FILE);
    bool exists = check.good();
    check.close();

    if (exists) {
        LoadStatus status = StorageManager::loadState(DB_FILE, inventory, txManager);
        if (!status.success) {
            std::cout << "ERROR: Damaged or invalid storage file (" << DB_FILE << "):\n";
            for (const auto& e : status.errors) {
                std::cout << " - " << e << "\n";
            }
            std::cout << "Refusing to silently replace damaged data. Please inspect or restore backup.\n";
            return 1;
        }
    } else {
        seedFictionalCatalog(inventory);
        std::string saveErr;
        if (!StorageManager::saveState(DB_FILE, inventory, txManager, saveErr)) {
            std::cout << "Warning during initial save: " << saveErr << "\n";
        }
    }

    bool eof = false;
    int choice = 0;

    while (!eof) {
        std::cout << "\n========= NOVATECH SUPPLIES INVENTORY SYSTEM =========\n"
                  << "1.  Display all products\n"
                  << "2.  Search by product ID\n"
                  << "3.  Search by product name\n"
                  << "4.  Add product\n"
                  << "5.  Update product information\n"
                  << "6.  Add stock (Stock In)\n"
                  << "7.  Remove stock (Stock Out)\n"
                  << "8.  Transfer stock between warehouses\n"
                  << "9.  Display low-stock products\n"
                  << "10. Display out-of-stock products\n"
                  << "11. View transaction history\n"
                  << "12. Display inventory summaries & valuation\n"
                  << "13. Generate HTML & CSS report\n"
                  << "14. Save and exit\n"
                  << "--- Decision Support & Creative Features ---\n"
                  << "15. Restocking Priority List (Challenge A)\n"
                  << "16. Purchasing Plan - Rs. 50,000 Budget (Challenge B)\n"
                  << "17. Warehouse Transfer Recommendations (Challenge C)\n"
                  << "18. Customer Request Advisor (Challenge D)\n"
                  << "19. Custom Budget Purchase Planner (Option C)\n";

        if (!readIntSafe("Select option (1-19): ", choice, eof)) {
            if (eof) break;
            continue;
        }

        if (choice == 1) {
            printProducts(inventory.getAllProducts());
        } else if (choice == 2) {
            std::string id;
if (!readLineSafe("Enter Product ID: ", id)) { eof = true; break; }
if (id.empty()) {
std::cout << "Product ID cannot be empty.\n";
continue;
}
const Product* p = inventory.findProductById(id);
if (!p) {
std::cout << "Product not found: " << id << "\n";
} else {
printProducts({*p});
}
} else if (choice == 3) {
std::string query;
if (!readLineSafe("Enter Product Name keyword: ", query)) { eof = true; break; }
if (query.empty()) {
std::cout << "Search keyword cannot be empty.\n";
continue;
}
printProducts(inventory.searchByName(query));
} else if (choice == 4) {
std::string id, name, cat, priceStr;
int qtyA = 0, qtyB = 0, minT = 0;
int64_t priceMinor = 0;
if (!readLineSafe("Product ID: ", id) ||
!readLineSafe("Product Name: ", name) ||
!readLineSafe("Category: ", cat) ||
!readLineSafe("Unit Price (e.g. 1200.50): ", priceStr)) {
eof = true;
break;
}
if (!Money::parseMinorUnits(priceStr, priceMinor)) {
std::cout << "Invalid unit price format.\n";
continue;
}
if (!readIntSafe("Warehouse A Quantity: ", qtyA, eof) ||
!readIntSafe("Warehouse B Quantity: ", qtyB, eof) ||
!readIntSafe("Minimum Stock Threshold: ", minT, eof)) {
continue;
}
try {
Product p(id, name, cat, priceMinor, qtyA, qtyB, minT);
InventoryManager backupInv = inventory;
std::string err;
if (!inventory.addProduct(p, err)) {
std::cout << "Error: " << err << "\n";
continue;
}
if (persistWithRollback(inventory, txManager, backupInv, txManager, inventory, txManager)) {
std::cout << "Product added successfully.\n";
}
} catch (const std::exception& ex) {
std::cout << "Validation Error: " << ex.what() << "\n";
}
} else if (choice == 5) {
std::string id, name, cat, priceStr;
int minT = 0;
int64_t priceMinor = 0;
if (!readLineSafe("Product ID to update: ", id)) { eof = true; break; }
if (!inventory.productExists(id)) {
std::cout << "Product not found: " << id << "\n";
continue;
}
if (!readLineSafe("New Name: ", name) ||
!readLineSafe("New Category: ", cat) ||
!readLineSafe("New Unit Price (e.g. 1500.00): ", priceStr)) {
eof = true;
break;
}
if (!Money::parseMinorUnits(priceStr, priceMinor)) {
std::cout << "Invalid unit price format.\n";
continue;
}
if (!readIntSafe("New Minimum Threshold: ", minT, eof)) continue;
InventoryManager backupInv = inventory;
std::string err;
if (!inventory.updateProduct(id, name, cat, priceMinor, minT, err)) {
std::cout << "Error: " << err << "\n";
continue;
}
if (persistWithRollback(inventory, txManager, backupInv, txManager, inventory, txManager)) {
std::cout << "Product updated successfully.\n";
}
} else if (choice == 6) {
std::string id, customRef, outRef, err;
Warehouse wh;
int qty = 0;
if (!readLineSafe("Product ID: ", id)) { eof = true; break; }
if (!readWarehouseSafe("Destination Warehouse (A or B): ", wh, eof)) continue;
if (!readIntSafe("Quantity to Add: ", qty, eof)) continue;
if (!readLineSafe("Transaction Reference (leave blank for auto): ", customRef)) { eof = true; break; }
InventoryManager backupInv = inventory;
TransactionManager backupTx = txManager;
if (!txManager.recordStockIn(inventory, id, wh, qty, customRef, outRef, err)) {
std::cout << "Stock In failed: " << err << "\n";
continue;
}
if (persistWithRollback(inventory, txManager, backupInv, backupTx, inventory, txManager)) {
std::cout << "Stock In recorded. Reference: " << outRef << "\n";
}
} else if (choice == 7) {
std::string id, customRef, outRef, err;
Warehouse wh;
int qty = 0;
if (!readLineSafe("Product ID: ", id)) { eof = true; break; }
if (!readWarehouseSafe("Source Warehouse (A or B): ", wh, eof)) continue;
if (!readIntSafe("Quantity to Remove: ", qty, eof)) continue;
if (!readLineSafe("Transaction Reference (leave blank for auto): ", customRef)) { eof = true; break; }
InventoryManager backupInv = inventory;
TransactionManager backupTx = txManager;
if (!txManager.recordStockOut(inventory, id, wh, qty, customRef, outRef, err)) {
std::cout << "Stock Out failed: " << err << "\n";
continue;
}
if (persistWithRollback(inventory, txManager, backupInv, backupTx, inventory, txManager)) {
std::cout << "Stock Out recorded. Reference: " << outRef << "\n";
}
} else if (choice == 8) {
std::string id, customRef, outRef, err;
Warehouse srcWh, dstWh;
int qty = 0;
if (!readLineSafe("Product ID: ", id)) { eof = true; break; }
if (!readWarehouseSafe("Source Warehouse (A or B): ", srcWh, eof)) continue;
if (!readWarehouseSafe("Destination Warehouse (A or B): ", dstWh, eof)) continue;
if (!readIntSafe("Quantity to Transfer: ", qty, eof)) continue;
if (!readLineSafe("Transaction Reference (leave blank for auto): ", customRef)) { eof = true; break; }
InventoryManager backupInv = inventory;
TransactionManager backupTx = txManager;
if (!txManager.recordTransfer(inventory, id, srcWh, dstWh, qty, customRef, outRef, err)) {
std::cout << "Transfer failed: " << err << "\n";
continue;
}
if (persistWithRollback(inventory, txManager, backupInv, backupTx, inventory, txManager)) {
std::cout << "Transfer completed. Reference: " << outRef << "\n";
}
} else if (choice == 9) {
printProducts(inventory.getLowStockProducts());
} else if (choice == 10) {
printProducts(inventory.getOutOfStockProducts());
} else if (choice == 11) {
printTransactions(txManager.getAllTransactions());
} else if (choice == 12) {
InventoryMetrics m = inventory.calculateMetrics();
std::cout << "\n--- Inventory Summary & Valuation ---\n"
<< "Total Products:        " << m.totalProducts << "\n"
<< "Total Available Units: " << m.totalAvailableUnits << "\n"
<< "In-Stock Products:     " << m.inStockCount << "\n"
<< "Low-Stock Products:    " << m.lowStockCount << "\n"
<< "Out-of-Stock Products: " << m.outOfStockCount << "\n"
<< "Warehouse A Value:     Rs. " << Money::formatMinorUnits(m.warehouseAValueMinor) << "\n"
<< "Warehouse B Value:     Rs. " << Money::formatMinorUnits(m.warehouseBValueMinor) << "\n"
<< "Total Inventory Value: Rs. " << Money::formatMinorUnits(m.totalValueMinor) << "\n";
if (m.hasHoldings) {
std::cout << "Highest-Value Holding: " << m.highestHoldingId << " (" << m.highestHoldingName
<< ") - Rs. " << Money::formatMinorUnits(m.highestHoldingValueMinor) << "\n"
<< "Lowest-Value Holding:  " << m.lowestHoldingId << " (" << m.lowestHoldingName
<< ") - Rs. " << Money::formatMinorUnits(m.lowestHoldingValueMinor) << "\n";
}
} else if (choice == 13) {
std::string repErr;
if (ReportGenerator::generateDashboardReport(HTML_FILE, CSS_FILE, inventory, txManager, repErr)) {
std::cout << "HTML & CSS report generated at: " << HTML_FILE << "\n";
} else {
std::cout << "Report generation failed: " << repErr << "\n";
}
} else if (choice == 14) {
std::string saveErr;
if (StorageManager::saveState(DB_FILE, inventory, txManager, saveErr)) {
std::cout << "Inventory saved cleanly to " << DB_FILE << ". Exiting.\n";
break;
} else {
std::cout << "Save error: " << saveErr << "\n";
}
} else if (choice == 15) {
auto list = DecisionEngine::getRestockingPriorities(inventory);
std::cout << "\n--- Prioritised Restocking List (Challenge A) ---\n";
if (list.empty()) {
std::cout << "All products are adequately stocked.\n";
} else {
int rank = 1;
for (const auto& r : list) {
std::cout << "#" << rank++ << " [" << r.productId << "] " << r.productName
<< " | Stock: " << r.currentTotal << "/" << r.minThreshold
<< " | Need: " << r.shortageUnits
<< " | Est. Cost: Rs. " << Money::formatMinorUnits(r.replenishmentCostMinor)
<< "\n    Reason: " << r.reason << "\n";
}
}
} else if (choice == 16) {
PurchasePlan plan = DecisionEngine::generatePurchasePlan(inventory, 5000000);
printPurchasePlan(plan);
} else if (choice == 17) {
auto recs = DecisionEngine::getWarehouseTransferAdvice(inventory);
std::cout << "\n--- Warehouse Transfer Recommendations (Challenge C) ---\n";
if (recs.empty()) {
std::cout << "Both warehouses meet per-warehouse minimums for all products.\n";
} else {
for (const auto& tr : recs) {
std::cout << "[" << tr.productId << "] " << tr.productName << ": " << tr.explanation << "\n";
}
}
} else if (choice == 18) {
std::string id;
Warehouse wh;
int qty = 0;
if (!readLineSafe("Product ID for Customer Request: ", id)) { eof = true; break; }
const Product* p = inventory.findProductById(id);
if (!p) {
std::cout << "Product not found: " << id << "\n";
continue;
}
if (!readWarehouseSafe("Requested Warehouse (A or B): ", wh, eof)) continue;
if (!readIntSafe("Requested Quantity: ", qty, eof)) continue;
CustomerFulfillmentAdvice adv = DecisionEngine::evaluateCustomerRequest(*p, wh, qty);
std::cout << "\n--- Customer Request Decision (Challenge D) ---\n"
<< "Product:     " << adv.productId << " - " << adv.productName << "\n"
<< "Request:     " << adv.requestedQty << " units from "
<< Product::warehouseToString(adv.requestedWarehouse) << "\n"
<< "Decision:    " << adv.recommendedAction << "\n"
<< "Reasoning:   " << adv.reasoning << "\n"
<< "Limitations: " << adv.limitations << "\n";
} else if (choice == 19) {
std::string budgetStr;
int64_t customBudgetMinor = 0;
if (!readLineSafe("Enter Custom Purchasing Budget (e.g. 25000.00): ", budgetStr)) { eof = true; break; }
if (!Money::parseMinorUnits(budgetStr, customBudgetMinor) || customBudgetMinor <= 0) {
std::cout << "Invalid budget amount.\n";
continue;
}
PurchasePlan plan = DecisionEngine::generatePurchasePlan(inventory, customBudgetMinor);
printPurchasePlan(plan);
} else {
std::cout << "Invalid menu selection. Please choose between 1 and 19.\n";
}
}
return 0;
}