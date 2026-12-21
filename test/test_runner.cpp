#include "DecisionEngine.h"
#include "InventoryManager.h"
#include "Money.h"
#include "ReportGenerator.h"
#include "StorageManager.h"
#include "TransactionManager.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>

namespace {

int passed = 0;
int failed = 0;

void check(bool cond, const std::string& name) {
    if (cond) {
        passed++;
        std::cout << "[PASS] " << name << "\n";
    } else {
        failed++;
        std::cout << "[FAIL] " << name << "\n";
    }
}

void runAllTests() {
    std::string err, ref;

    // T01: Add a valid product
    InventoryManager inv;
    TransactionManager tx;
    bool t01 = inv.addProduct(Product("P01", "Keyboard", "Peripherals", 250000, 18, 7, 10), err);
    check(t01 && inv.productExists("P01"), "T01: Add a valid product");

    // T02: Reject a duplicate product ID
    bool t02 = !inv.addProduct(Product("P01", "Duplicate", "Peripherals", 100000, 5, 5, 5), err);
    check(t02 && inv.getAllProducts().size() == 1, "T02: Reject a duplicate product ID");

    // T03: Search for an existing product
    const Product* found = inv.findProductById("P01");
    auto byName = inv.searchByName("key");
    check(found != nullptr && found->getName() == "Keyboard" && byName.size() == 1, "T03: Search for an existing product");

    // T04: Search for a nonexistent product
    check(inv.findProductById("P999") == nullptr && inv.searchByName("Nonexistent").empty(), "T04: Search for a nonexistent product");

    // T05: Add stock
    bool t05 = tx.recordStockIn(inv, "P01", Warehouse::WarehouseA, 5, "REF-05", ref, err);
    check(t05 && inv.findProductById("P01")->getWarehouseAQty() == 23, "T05: Add stock");

    // T06: Remove stock
    bool t06 = tx.recordStockOut(inv, "P01", Warehouse::WarehouseB, 3, "REF-06", ref, err);
    check(t06 && inv.findProductById("P01")->getWarehouseBQty() == 4, "T06: Remove stock");

    // T07: Reject excessive stock removal
    bool t07 = !tx.recordStockOut(inv, "P01", Warehouse::WarehouseB, 10, "REF-07", ref, err);
    check(t07 && inv.findProductById("P01")->getWarehouseBQty() == 4, "T07: Reject excessive stock removal");

    // T08: Reject a negative quantity
    bool t08 = !tx.recordStockIn(inv, "P01", Warehouse::WarehouseA, -4, "REF-08", ref, err);
    check(t08, "T08: Reject a negative quantity");

    // T09: Reject a zero quantity
    bool t09 = !tx.recordStockOut(inv, "P01", Warehouse::WarehouseA, 0, "REF-09", ref, err);
    check(t09, "T09: Reject a zero quantity");

    // T10: Classify out-of-stock products
    inv.addProduct(Product("P02", "USB Dock", "Accessories", 450000, 0, 0, 8), err);
    check(inv.findProductById("P02")->getStockStatus() == StockStatus::OutOfStock && inv.getOutOfStockProducts().size() == 1,
          "T10: Classify out-of-stock products");

    // T11: Classify low-stock products
    inv.addProduct(Product("P03", "Mouse", "Peripherals", 120000, 2, 3, 6), err);
    check(inv.findProductById("P03")->getStockStatus() == StockStatus::LowStock && inv.getLowStockProducts().size() == 1,
          "T11: Classify low-stock products");

    // T12: Classify stock at its threshold
    inv.addProduct(Product("P04", "Webcam", "Peripherals", 300000, 5, 5, 10), err);
    check(inv.findProductById("P04")->getStockStatus() == StockStatus::InStock,
          "T12: Classify stock at its threshold");

    // T13: Calculate inventory value
    InventoryMetrics m = inv.calculateMetrics();
    int64_t expectedVal = (27LL * 250000LL) + (0LL * 450000LL) + (5LL * 120000LL) + (10LL * 300000LL);
    check(m.totalValueMinor == expectedVal, "T13: Calculate inventory value accurately");

    // T14: Transfer stock successfully (6 Keyboards A -> B)
    InventoryManager scenInv;
    TransactionManager scenTx;
    scenInv.addProduct(Product("KB", "Keyboard", "Peripherals", 250000, 18, 7, 10), err);
    scenInv.addProduct(Product("DK", "USB-C Dock", "Accessories", 450000, 0, 9, 8), err);
    bool t14 = scenTx.recordTransfer(scenInv, "KB", Warehouse::WarehouseA, Warehouse::WarehouseB, 6, "TR-14", ref, err);
    check(t14 && scenInv.findProductById("KB")->getWarehouseAQty() == 12 && scenInv.findProductById("KB")->getWarehouseBQty() == 13,
          "T14: Transfer stock successfully");

    // T15 & T16: Reject an invalid transfer & preserve stock (8 USB-C Docks A -> B fails)
    bool t15 = !scenTx.recordTransfer(scenInv, "DK", Warehouse::WarehouseA, Warehouse::WarehouseB, 8, "TR-15", ref, err);
    check(t15, "T15: Reject an invalid transfer");
    check(scenInv.findProductById("DK")->getWarehouseAQty() == 0 && scenInv.findProductById("DK")->getWarehouseBQty() == 9,
          "T16: Preserve stock after a failed transfer");

    // T17 & T24: Save and reload inventory + preserve transaction history after restart
    const std::string dbPath = "data/test_novatech.db";
    std::remove(dbPath.c_str());
    bool saved = StorageManager::saveState(dbPath, scenInv, scenTx, err);
    InventoryManager reloadedInv;
    TransactionManager reloadedTx;
    LoadStatus loadSt = StorageManager::loadState(dbPath, reloadedInv, reloadedTx);
    std::remove(dbPath.c_str());
    check(saved && loadSt.success && reloadedInv.getAllProducts().size() == 2, "T17: Save and reload inventory");
    check(reloadedTx.getAllTransactions().size() == 1 && reloadedTx.getAllTransactions()[0].getReference() == "TR-14",
          "T24: Preserve transaction history after restarting");

    // T18: Handle damaged data
    const std::string badDb = "data/test_damaged.db";
    {
        std::ofstream f(badDb);
        f << "NOVATECH_DB|1\nCOUNTS|1|0\nPROD|BROKEN_LINE\nEND|1|0\n";
    }
    InventoryManager dmgInv;
    TransactionManager dmgTx;
    LoadStatus dmgSt = StorageManager::loadState(badDb, dmgInv, dmgTx);
    std::remove(badDb.c_str());
    check(!dmgSt.success && !dmgSt.errors.empty(), "T18: Handle damaged data safely");

    // T19: Generate an accurate HTML report (including <, >, & escaping)
    inv.addProduct(Product("P05", "Cable <A&B>", "Cables", 50000, 3, 2, 5), err);
    const std::string repHtml = "reports/test_dash.html";
    const std::string repCss = "reports/dashboard.css";
    bool repOk = ReportGenerator::generateDashboardReport(repHtml, repCss, inv, tx, err);
    std::ifstream htmlIn(repHtml);
    std::string htmlText((std::istreambuf_iterator<char>(htmlIn)), std::istreambuf_iterator<char>());
    htmlIn.close();
    std::remove(repHtml.c_str());
    check(repOk && htmlText.find("Cable &lt;A&amp;B&gt;") != std::string::npos && htmlText.find("<A&B>") == std::string::npos,
          "T19: Generate an accurate HTML report with special character escaping");

    // T20: Generate restocking recommendations
    auto priorities = DecisionEngine::getRestockingPriorities(inv);
    check(!priorities.empty() && priorities[0].productId == "P02", "T20: Generate restocking recommendations");

    // T21: Keep purchases within budget (Challenge B Rs. 50,000 scenario)
    InventoryManager budgetInv;
    budgetInv.addProduct(Product("M1", "Mouse", "Peripherals", 120000, 1, 1, 10), err);
    budgetInv.addProduct(Product("K1", "Keyboard", "Peripherals", 250000, 0, 0, 6), err);
    budgetInv.addProduct(Product("MON", "Monitor", "Displays", 1800000, 1, 0, 3), err);
    budgetInv.addProduct(Product("HUB", "USB Hub", "Accessories", 90000, 2, 1, 8), err);
    budgetInv.addProduct(Product("HS", "Headset", "Audio", 350000, 1, 1, 5), err);
    PurchasePlan plan = DecisionEngine::generatePurchasePlan(budgetInv, 5000000);
    check(plan.totalEstimatedCostMinor <= 5000000 && plan.remainingBudgetMinor >= 0 && !plan.items.empty(),
          "T21: Keep purchases within budget");

    // T22: Prevent duplicate transaction references
    bool t22 = !tx.recordStockIn(inv, "P01", Warehouse::WarehouseA, 2, "REF-05", ref, err);
    check(t22, "T22: Prevent duplicate transaction references");

    // T23: Handle non-numeric input
    int64_t dummyPrice = 0;
    bool t23 = !Money::parseMinorUnits("abc", dummyPrice) && !Money::parseMinorUnits("12.345", dummyPrice);
    check(t23, "T23: Handle non-numeric and invalid decimal input");

    // Edge Case 1: Same-warehouse transfer rejection
    bool ec1 = !scenTx.recordTransfer(scenInv, "KB", Warehouse::WarehouseA, Warehouse::WarehouseA, 2, "EC-01", ref, err);
    check(ec1, "EC01: Reject transfer to the same warehouse");

    // Edge Case 2: Arithmetic overflow protection on huge valuation
    int64_t mulOut = 0;
    bool ec2 = !Money::safeMultiply(std::numeric_limits<int64_t>::max() / 2, 3, mulOut);
    check(ec2, "EC02: Prevent integer overflow in monetary multiplication");

    // Edge Case 3: Warehouse distribution respects balanced minimum thresholds
    InventoryManager distInv;
    distInv.addProduct(Product("WC", "Webcam", "Peripherals", 300000, 5, 5, 10), err);
    auto whAdvice = DecisionEngine::getWarehouseTransferAdvice(distInv);
    check(whAdvice.empty(), "EC03: Warehouse distribution respects balanced minimum thresholds");

    // Section 13 Exercise 1 Verification
    InventoryManager exInv;
    TransactionManager exTx;
    exInv.addProduct(Product("EX1", "Exercise Item", "Test", 10000, 10, 0, 5), err);
    int succCount = 0;
    if (exTx.recordStockOut(exInv, "EX1", Warehouse::WarehouseA, 4, "", ref, err)) succCount++;
    if (exTx.recordStockIn(exInv, "EX1", Warehouse::WarehouseA, 3, "", ref, err)) succCount++;
    if (exTx.recordStockOut(exInv, "EX1", Warehouse::WarehouseA, 9, "", ref, err)) succCount++;
    if (exTx.recordStockOut(exInv, "EX1", Warehouse::WarehouseA, 2, "", ref, err)) succCount++;
    if (exTx.recordStockIn(exInv, "EX1", Warehouse::WarehouseA, 5, "", ref, err)) succCount++;
    check(exInv.findProductById("EX1")->getWarehouseAQty() == 5 && succCount == 4,
          "EX01: Section 13 Exercise 1 trace verified (final stock=5, successful=4)");
}

}

int main() {
    runAllTests();
std::cout << "\nSummary: " << passed << " passed, " << failed << " failed.\n";
return (failed == 0) ? 0 : 1;
}