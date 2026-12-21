#ifndef DECISION_ENGINE_H
#define DECISION_ENGINE_H

#include "InventoryManager.h"
#include <cstdint>
#include <string>
#include <vector>

struct RestockPriorityItem {
    std::string productId;
    std::string productName;
    int currentTotal = 0;
    int minThreshold = 0;
    int shortageUnits = 0;
    int64_t unitCostMinor = 0;
    int64_t replenishmentCostMinor = 0;
    int urgencyScore = 0;
    std::string reason;
};

struct PurchaseRecommendation {
    std::string productId;
    std::string productName;
    int recommendedQty = 0;
    int64_t unitCostMinor = 0;
    int64_t totalCostMinor = 0;
    std::string reason;
};

struct PurchasePlan {
    int64_t budgetMinor = 0;
    int64_t totalEstimatedCostMinor = 0;
    int64_t remainingBudgetMinor = 0;
    std::vector<PurchaseRecommendation> items;
    std::string strategyExplanation;
};

struct TransferRecommendation {
    std::string productId;
    std::string productName;
    Warehouse fromWarehouse = Warehouse::None;
    Warehouse toWarehouse = Warehouse::None;
    int suggestedQty = 0;
    bool canResolveShortage = false;
    std::string explanation;
};

struct CustomerFulfillmentAdvice {
    std::string productId;
    std::string productName;
    Warehouse requestedWarehouse = Warehouse::None;
    int requestedQty = 0;
    std::string recommendedAction;
    std::string reasoning;
    std::string limitations;
};

class DecisionEngine {
public:
    static std::vector<RestockPriorityItem> getRestockingPriorities(const InventoryManager& inventory);
    static PurchasePlan generatePurchasePlan(const InventoryManager& inventory, int64_t budgetMinor);
    static std::vector<TransferRecommendation> getWarehouseTransferAdvice(const InventoryManager& inventory);
    static CustomerFulfillmentAdvice evaluateCustomerRequest(const Product& product,
                                                             Warehouse requestedWarehouse,
                                                             int requestedQty);
};

#endif
