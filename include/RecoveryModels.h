#ifndef RECOVERY_MODELS_H
#define RECOVERY_MODELS_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

enum class OrderStatus {
    Pending,
    Safe,
    Backordered
};

struct IncomingDelivery {
    std::string deliveryRef;
    std::string warehouseId;
    std::string sku;
    int expectedQty = 0;
    int actualQty = 0;
    bool processed = false;
};

struct DeliveryCorrection {
    std::string correctionId;
    std::string deliveryRef;
    std::string warehouseId;
    std::string sku;
    int previousActualQty = 0;
    int newActualQty = 0;
    int deltaQty = 0;
};

struct TransferRoute {
    std::string routeId;
    std::string fromWarehouse;
    std::string toWarehouse;
    int travelTime = 0;
    int maxCapacity = 0;
    int usedCapacity = 0;

    int remainingCapacity() const {
        return maxCapacity - usedCapacity;
    }
};

struct CustomerOrder {
    std::string orderId;
    int priorityTier = 99;
    int64_t dispatchTime = 0;
    std::string dispatchWarehouse;

    std::map<std::string, int> requiredBySku;
    std::map<std::string, int> reservedBySku;
    OrderStatus status = OrderStatus::Pending;

    int getRequired(const std::string& sku) const {
        auto it = requiredBySku.find(sku);
        return (it != requiredBySku.end()) ? it->second : 0;
    }

    int getReserved(const std::string& sku) const {
        auto it = reservedBySku.find(sku);
        return (it != reservedBySku.end()) ? it->second : 0;
    }

    int getShortage(const std::string& sku) const {
        int req = getRequired(sku);
        int res = getReserved(sku);
        return (req > res) ? (req - res) : 0;
    }

    bool isFullyCovered() const {
        for (const auto& kv : requiredBySku) {
            if (getReserved(kv.first) < kv.second) {
                return false;
            }
        }
        return true;
    }
};

struct TransferAction {
    std::string routeId;
    std::string fromWarehouse;
    std::string toWarehouse;
    std::string sku;
    int qty = 0;
    std::string benefactorOrderId;
    std::string displacedOrderId;
};

struct DisplacementRecord {
    std::string sku;
    int qty = 0;
    std::string fromOrderId;
    std::string toOrderId;
    std::string viaRouteId;
    std::string reason;
};

struct RecoveryPlan {
    std::string planId;
    uint64_t baselineStateHash = 0;
    bool isValid = false;
    bool committed = false;

    std::map<std::string, std::map<std::string, int>> proposedPhysicalStock;
    std::map<std::string, CustomerOrder> proposedOrders;
    std::vector<TransferRoute> proposedRoutes;

    std::vector<TransferAction> transfers;
    std::vector<DisplacementRecord> displacementChain;
    std::vector<std::string> decisionLogs;
    std::string summaryMessage;
};

#endif
