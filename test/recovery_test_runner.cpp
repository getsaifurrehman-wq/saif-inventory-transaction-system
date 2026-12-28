#include "RecoveryEngine.h"
#include <iostream>
#include <string>
#include <vector>

namespace {
int passed = 0;
void check(bool cond, const std::string& name) {
    if (!cond) { std::cerr << "[FAIL] " << name << "\n"; std::exit(1); }
    passed++;
    std::cout << "[PASS] " << name << "\n";
}

void testCustomerCaseAndShuffle() {
    auto runCase = [](bool rev) -> RecoveryPlan {
        RecoveryEngine eng;
        if (!rev) {
            eng.setPhysicalStock("A", "SKU-100", 0);
            eng.setPhysicalStock("B", "SKU-100", 6);
            eng.setPhysicalStock("C", "SKU-100", 3);
            eng.registerExpectedDelivery({"DEL-001", "A", "SKU-100", 6, 0, false});
            eng.addRoute({"R-BA", "B", "A", 30, 4, 0});
            eng.addRoute({"R-CB", "C", "B", 20, 2, 0});
            eng.addOrder({"O1", 1, 60, "A", {{"SKU-100", 6}}, {{"SKU-100", 0}}, OrderStatus::Pending});
            eng.addOrder({"O2", 2, 90, "B", {{"SKU-100", 4}}, {{"SKU-100", 4}}, OrderStatus::Pending});
            eng.addOrder({"O3", 3, 120, "C", {{"SKU-100", 2}}, {{"SKU-100", 2}}, OrderStatus::Pending});
        } else {
            eng.addOrder({"O3", 3, 120, "C", {{"SKU-100", 2}}, {{"SKU-100", 2}}, OrderStatus::Pending});
            eng.addOrder({"O2", 2, 90, "B", {{"SKU-100", 4}}, {{"SKU-100", 4}}, OrderStatus::Pending});
            eng.addOrder({"O1", 1, 60, "A", {{"SKU-100", 6}}, {{"SKU-100", 0}}, OrderStatus::Pending});
            eng.addRoute({"R-CB", "C", "B", 20, 2, 0});
            eng.addRoute({"R-BA", "B", "A", 30, 4, 0});
            eng.registerExpectedDelivery({"DEL-001", "A", "SKU-100", 6, 0, false});
            eng.setPhysicalStock("C", "SKU-100", 3);
            eng.setPhysicalStock("B", "SKU-100", 6);
            eng.setPhysicalStock("A", "SKU-100", 0);
        }
        std::string msg;
        eng.recordSupplierDelivery("DEL-001", "A", "SKU-100", 2, msg);
        RecoveryPlan plan = eng.generateRecoveryPreview("PLAN-ABC");
        eng.commitRecoveryPlan(plan, msg);
        check(eng.getFreeStock("A", "SKU-100") == 0, "Customer Case: Free stock A == 0");
        check(eng.getFreeStock("B", "SKU-100") == 0, "Customer Case: Free stock B == 0");
        check(eng.getFreeStock("C", "SKU-100") == 1, "Customer Case: Free stock C == 1");
        return plan;
    };
    RecoveryPlan p1 = runCase(false);
    RecoveryPlan p2 = runCase(true);
    check(p1.proposedOrders["O1"].status == OrderStatus::Safe, "Customer Case: O1 Safe");
    check(p1.proposedOrders["O2"].status == OrderStatus::Safe, "Customer Case: O2 Safe");
    check(p1.proposedOrders["O3"].status == OrderStatus::Backordered, "Customer Case: O3 Backordered");
    check(p1.proposedOrders["O1"].status == p2.proposedOrders["O1"].status &&
          p1.proposedOrders["O2"].status == p2.proposedOrders["O2"].status &&
          p1.proposedOrders["O3"].status == p2.proposedOrders["O3"].status,
          "Customer Case: Shuffled rows produce identical outcome");
}
void testExtraScenarios() {
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 2); eng.setPhysicalStock("B", "SKU-1", 4);
        eng.addRoute({"R-BA", "B", "A", 10, 4, 0});
        eng.addOrder({"O-HIGH", 1, 50, "A", {{"SKU-1", 6}}, {{"SKU-1", 2}}, OrderStatus::Pending});
        eng.addOrder({"O-LOW", 3, 50, "B", {{"SKU-1", 4}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-PRIO");
        check(p.proposedOrders["O-HIGH"].status == OrderStatus::Safe && p.proposedOrders["O-LOW"].status == OrderStatus::Backordered, "Test 2: Priority order protected over lower tier");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 0); eng.setPhysicalStock("B", "SKU-1", 10);
        eng.addRoute({"R-SLOW", "B", "A", 90, 10, 0});
        eng.addOrder({"O1", 1, 60, "A", {{"SKU-1", 5}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-DEADLINE");
        check(p.proposedOrders["O1"].status == OrderStatus::Backordered, "Test 3: Missed deadline blocks available stock");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 5);
        eng.addOrder({"O-BETA", 1, 100, "A", {{"SKU-1", 5}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        eng.addOrder({"O-ALPHA", 1, 100, "A", {{"SKU-1", 5}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-TIE");
        check(p.proposedOrders["O-ALPHA"].status == OrderStatus::Safe && p.proposedOrders["O-BETA"].status == OrderStatus::Backordered, "Test 4: Tied priority/time resolved by ascending orderId");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 0); eng.setPhysicalStock("A", "SKU-2", 0);
        eng.setPhysicalStock("B", "SKU-1", 5); eng.setPhysicalStock("B", "SKU-2", 5);
        eng.addRoute({"R-BA", "B", "A", 15, 6, 0});
        eng.addOrder({"O1", 1, 60, "A", {{"SKU-1", 4}, {"SKU-2", 4}}, {{"SKU-1", 0}, {"SKU-2", 0}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-CAP");
        check(p.proposedOrders["O1"].status == OrderStatus::Backordered && p.proposedRoutes[0].usedCapacity == 0, "Test 5: Two SKUs share single route capacity");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 3); eng.setPhysicalStock("A", "SKU-2", 0); eng.setPhysicalStock("B", "SKU-1", 2);
        eng.addRoute({"R-BA", "B", "A", 10, 5, 0});
        eng.addOrder({"O1", 1, 60, "A", {{"SKU-1", 5}, {"SKU-2", 2}}, {{"SKU-1", 3}, {"SKU-2", 0}}, OrderStatus::Pending});
        eng.addOrder({"O2", 2, 60, "A", {{"SKU-1", 3}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-MULTI");
        check(p.proposedOrders["O1"].status == OrderStatus::Backordered && p.proposedOrders["O2"].status == OrderStatus::Safe, "Test 6: Multi-SKU rollback releases stock for waiting order");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("W1", "SKU-X", 0); eng.setPhysicalStock("W2", "SKU-X", 2);
        eng.setPhysicalStock("W3", "SKU-X", 2); eng.setPhysicalStock("W4", "SKU-X", 2);
        eng.addRoute({"R21", "W2", "W1", 10, 2, 0}); eng.addRoute({"R32", "W3", "W2", 10, 2, 0}); eng.addRoute({"R43", "W4", "W3", 10, 2, 0});
        eng.addOrder({"O1", 1, 60, "W1", {{"SKU-X", 2}}, {{"SKU-X", 0}}, OrderStatus::Pending});
        eng.addOrder({"O2", 2, 70, "W2", {{"SKU-X", 2}}, {{"SKU-X", 2}}, OrderStatus::Pending});
        eng.addOrder({"O3", 3, 80, "W3", {{"SKU-X", 2}}, {{"SKU-X", 2}}, OrderStatus::Pending});
        eng.addOrder({"O4", 4, 90, "W4", {{"SKU-X", 2}}, {{"SKU-X", 2}}, OrderStatus::Pending});
        RecoveryPlan p = eng.generateRecoveryPreview("P-CHAIN4");
        check(p.displacementChain.size() == 3 && p.proposedOrders["O3"].status == OrderStatus::Safe && p.proposedOrders["O4"].status == OrderStatus::Backordered, "Test 7: 4-order cascading displacement chain");
    }
    {
        RecoveryEngine eng;
        eng.setPhysicalStock("A", "SKU-1", 0); eng.setPhysicalStock("B", "SKU-1", 5);
        eng.registerExpectedDelivery({"DEL-99", "A", "SKU-1", 5, 0, false});
        eng.addRoute({"R-BA", "B", "A", 10, 5, 0});
        eng.addOrder({"O1", 1, 60, "A", {{"SKU-1", 5}}, {{"SKU-1", 0}}, OrderStatus::Pending});
        std::string msg, err;
        check(eng.recordSupplierDelivery("DEL-99", "A", "SKU-1", 2, msg), "Test 8a: Delivery recorded");
        check(!eng.recordSupplierDelivery("DEL-99", "A", "SKU-1", 2, msg), "Test 8b: Duplicate delivery ignored");
        check(eng.correctSupplierDelivery("CORR-1", "DEL-99", 3, msg), "Test 8c: Separate correction recorded");
        RecoveryPlan stale = eng.generateRecoveryPreview("PLAN-STALE");
        check(eng.getPhysicalStock("B", "SKU-1") == 5, "Test 8d: Preview does not mutate stock");
        eng.setPhysicalStock("B", "SKU-1", 4);
        check(!eng.commitRecoveryPlan(stale, msg), "Test 8e: Stale preview rejected on state change");
        RecoveryPlan valid = eng.generateRecoveryPreview("PLAN-VALID");
        check(eng.commitRecoveryPlan(valid, msg), "Test 8f: Valid plan committed atomically");
        check(eng.saveStateAtomic("data/test_state.db", false, err), "Test 8g: State saved atomically");
        eng.setPhysicalStock("A", "SKU-1", 999);
        check(!eng.saveStateAtomic("data/test_state.db", true, err), "Test 8h: Crash simulation preserves disk state");
        RecoveryEngine restarted;
        check(restarted.loadState("data/test_state.db", err) && restarted.getPhysicalStock("A", "SKU-1") == 5, "Test 8i: Restart recovers pre-crash state");
        check(!restarted.recordSupplierDelivery("DEL-99", "A", "SKU-1", 3, msg) && !restarted.commitRecoveryPlan(valid, msg), "Test 8j: Post-restart duplicate delivery & plan blocked");
    }
}
}

int main() {
    testCustomerCaseAndShuffle();
    testExtraScenarios();
    std::cout << "\nAll " << passed << " SAIF-008 assertions passed successfully!\n";
    return 0;
}
