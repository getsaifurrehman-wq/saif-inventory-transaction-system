#include "DecisionEngine.h"
#include "Money.h"
#include <algorithm>

std::vector<RestockPriorityItem> DecisionEngine::getRestockingPriorities(const InventoryManager& inventory) {
    std::vector<RestockPriorityItem> list;
    auto products = inventory.getAllProducts();

    for (const auto& p : products) {
        int total = p.getTotalQty();
        int minT = p.getMinThreshold();
        bool whShortage = p.hasWarehouseShortage();

        if (total >= minT && !whShortage) continue;

        RestockPriorityItem item;
        item.productId = p.getId();
        item.productName = p.getName();
        item.currentTotal = total;
        item.minThreshold = minT;
        item.shortageUnits = (total < minT) ? (minT - total) : 1;
        item.unitCostMinor = p.getUnitPriceMinor();
        Money::safeMultiply(item.unitCostMinor, item.shortageUnits, item.replenishmentCostMinor);

        int score = 0;
        std::string reason;

        if (total == 0) {
            score += 1000;
            reason = "Out of stock (0 units) - highest urgency";
        } else if (total < minT) {
            int deficitRatio = ((minT - total) * 100) / (minT > 0 ? minT : 1);
            score += 500 + deficitRatio;
            reason = "Below minimum threshold (" + std::to_string(total) + "/" + std::to_string(minT) + ")";
        } else {
            score += 200;
            reason = "Combined stock meets threshold, but warehouse imbalance exists";
        }

        if (whShortage) {
            score += 50;
            reason += "; warehouse shortage (A=" + std::to_string(p.getWarehouseAQty()) +
                      ", B=" + std::to_string(p.getWarehouseBQty()) + ")";
        }

        item.urgencyScore = score;
        item.reason = reason;
        list.push_back(item);
    }

    std::sort(list.begin(), list.end(), [](const RestockPriorityItem& a, const RestockPriorityItem& b) {
        if (a.urgencyScore != b.urgencyScore) {
            return a.urgencyScore > b.urgencyScore;
        }
        if (a.unitCostMinor != b.unitCostMinor) {
            return a.unitCostMinor < b.unitCostMinor;
        }
        return a.productId < b.productId;
    });

    return list;
}

PurchasePlan DecisionEngine::generatePurchasePlan(const InventoryManager& inventory, int64_t budgetMinor) {
    PurchasePlan plan;
    plan.budgetMinor = budgetMinor;
    plan.remainingBudgetMinor = budgetMinor;
    plan.strategyExplanation =
        "Prioritises out-of-stock and most urgent low-stock items first, breaking ties by lower unit cost "
        "so limited funds replenish multiple essential items rather than being exhausted on a single expensive item.";

    if (budgetMinor <= 0) return plan;

    auto priorities = getRestockingPriorities(inventory);

    for (const auto& item : priorities) {
        if (item.unitCostMinor <= 0 || item.shortageUnits <= 0) continue;
        if (plan.remainingBudgetMinor < item.unitCostMinor) continue;

        int maxAffordable = static_cast<int>(plan.remainingBudgetMinor / item.unitCostMinor);
        int buyQty = std::min(item.shortageUnits, maxAffordable);

        if (buyQty > 0) {
            int64_t lineCost = 0;
            if (!Money::safeMultiply(item.unitCostMinor, buyQty, lineCost)) continue;

            PurchaseRecommendation rec;
            rec.productId = item.productId;
            rec.productName = item.productName;
            rec.recommendedQty = buyQty;
            rec.unitCostMinor = item.unitCostMinor;
            rec.totalCostMinor = lineCost;
            rec.reason = item.reason + " -> buying " + std::to_string(buyQty) +
                         " of " + std::to_string(item.shortageUnits) + " needed units";

            plan.items.push_back(rec);
            plan.totalEstimatedCostMinor += lineCost;
            plan.remainingBudgetMinor -= lineCost;
        }
    }

    return plan;
}

std::vector<TransferRecommendation> DecisionEngine::getWarehouseTransferAdvice(const InventoryManager& inventory) {
    std::vector<TransferRecommendation> recs;
    auto products = inventory.getAllProducts();

    for (const auto& p : products) {
        int perWhMin = (p.getMinThreshold() + 1) / 2;
        int qtyA = p.getWarehouseAQty();
        int qtyB = p.getWarehouseBQty();

        if (qtyA >= perWhMin && qtyB >= perWhMin) continue;

        TransferRecommendation tr;
        tr.productId = p.getId();
        tr.productName = p.getName();

        if (qtyA < perWhMin && qtyB >= perWhMin) {
            int needed = perWhMin - qtyA;
            int surplus = qtyB - perWhMin;
            tr.fromWarehouse = Warehouse::WarehouseB;
            tr.toWarehouse = Warehouse::WarehouseA;
            if (surplus <= 0) {
                tr.suggestedQty = 0;
                tr.canResolveShortage = false;
                tr.explanation = "Warehouse A is short (" + std::to_string(qtyA) + "/" + std::to_string(perWhMin) +
                                 "), but Warehouse B (" + std::to_string(qtyB) + ") has 0 surplus above its minimum.";
            } else {
                tr.suggestedQty = std::min(needed, surplus);
                tr.canResolveShortage = (tr.suggestedQty >= needed);
                tr.explanation = "Transfer " + std::to_string(tr.suggestedQty) +
                                 " units from Warehouse B to Warehouse A without dropping B below " +
                                 std::to_string(perWhMin) + ".";
            }
            recs.push_back(tr);
        } else if (qtyB < perWhMin && qtyA >= perWhMin) {
            int needed = perWhMin - qtyB;
            int surplus = qtyA - perWhMin;
            tr.fromWarehouse = Warehouse::WarehouseA;
            tr.toWarehouse = Warehouse::WarehouseB;
            if (surplus <= 0) {
                tr.suggestedQty = 0;
                tr.canResolveShortage = false;
                tr.explanation = "Warehouse B is short (" + std::to_string(qtyB) + "/" + std::to_string(perWhMin) +
                                 "), but Warehouse A (" + std::to_string(qtyA) + ") has 0 surplus above its minimum.";
            } else {
                tr.suggestedQty = std::min(needed, surplus);
                tr.canResolveShortage = (tr.suggestedQty >= needed);
                tr.explanation = "Transfer " + std::to_string(tr.suggestedQty) +
                                 " units from Warehouse A to Warehouse B without dropping A below " +
                                 std::to_string(perWhMin) + ".";
            }
            recs.push_back(tr);
        } else {
            tr.fromWarehouse = Warehouse::None;
            tr.toWarehouse = Warehouse::None;
            tr.suggestedQty = 0;
            tr.canResolveShortage = false;
            tr.explanation = "Both warehouses are below minimum (" + std::to_string(qtyA) + " and " +
                             std::to_string(qtyB) + " vs min " + std::to_string(perWhMin) +
                             "); external restocking is required.";
            recs.push_back(tr);
        }
    }

    return recs;
}

CustomerFulfillmentAdvice DecisionEngine::evaluateCustomerRequest(const Product& product,
                                                                  Warehouse requestedWarehouse,
                                                                  int requestedQty) {
    CustomerFulfillmentAdvice advice;
    advice.productId = product.getId();
    advice.productName = product.getName();
    advice.requestedWarehouse = requestedWarehouse;
    advice.requestedQty = requestedQty;

    if (requestedQty <= 0) {
        advice.recommendedAction = "Reject Request";
        advice.reasoning = "Requested quantity must be a positive whole number.";
        advice.limitations = "None.";
        return advice;
    }

    int perWhMin = (product.getMinThreshold() + 1) / 2;
    int reqAvail = (requestedWarehouse == Warehouse::WarehouseA) ? product.getWarehouseAQty() : product.getWarehouseBQty();
    int otherAvail = (requestedWarehouse == Warehouse::WarehouseA) ? product.getWarehouseBQty() : product.getWarehouseAQty();
    Warehouse otherWh = (requestedWarehouse == Warehouse::WarehouseA) ? Warehouse::WarehouseB : Warehouse::WarehouseA;

    if (requestedQty <= reqAvail) {
        advice.recommendedAction = "Fulfil Directly from " + Product::warehouseToString(requestedWarehouse);
        advice.reasoning = "Sufficient stock (" + std::to_string(reqAvail) + " units) is available locally.";
        if (reqAvail - requestedQty < perWhMin) {
            advice.limitations = "Fulfilling will drop " + Product::warehouseToString(requestedWarehouse) +
                                 " below its minimum threshold (" + std::to_string(perWhMin) + ").";
        } else {
            advice.limitations = "Warehouse remains at or above minimum threshold.";
        }
        return advice;
    }

    int deficit = requestedQty - reqAvail;
    int otherSurplus = otherAvail - perWhMin;

    if (otherSurplus >= deficit) {
        advice.recommendedAction = "Transfer " + std::to_string(deficit) + " units from " +
                                   Product::warehouseToString(otherWh) + " then Fulfil";
        advice.reasoning = Product::warehouseToString(otherWh) + " can supply " + std::to_string(deficit) +
                           " units while staying at or above its minimum threshold (" + std::to_string(perWhMin) + ").";
        advice.limitations = "Requires inter-warehouse transit time and leaves " +
                             Product::warehouseToString(requestedWarehouse) + " at 0 units after dispatch.";
    } else if (reqAvail + otherAvail >= requestedQty) {
        advice.recommendedAction = "Split Fulfilment or Partial Dispatch (" + std::to_string(reqAvail) +
                                   " now, " + std::to_string(deficit) + " from " + Product::warehouseToString(otherWh) + ")";
        advice.reasoning = "Combined stock (" + std::to_string(reqAvail + otherAvail) +
") covers the order, but transferring " + std::to_string(deficit) +
" units would drop " + Product::warehouseToString(otherWh) + " below its minimum safety stock.";
advice.limitations = "Customer receives two shipments or safety stock threshold is temporarily breached.";
} else {
advice.recommendedAction = "Reject or Backorder (" + std::to_string(reqAvail) + " available now)";
advice.reasoning = "Total combined stock across both warehouses (" + std::to_string(reqAvail + otherAvail) +
") is less than requested (" + std::to_string(requestedQty) + ").";
advice.limitations = "Cannot complete full order until external supplier stock arrives.";
}
return advice;
}