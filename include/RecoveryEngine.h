#ifndef RECOVERY_ENGINE_H
#define RECOVERY_ENGINE_H

#include "RecoveryModels.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

struct AffectedOrderInfo {
    std::string orderId;
    int priorityTier = 99;
    int64_t dispatchTime = 0;
    std::string dispatchWarehouse;
    std::map<std::string, int> shortageBySku;
};

struct SupervisorRecommendation {
    std::string orderId;
    std::string bottleneckType;
    std::string resourceId;
    int additionalUnitsNeeded = 0;
    std::string impactExplanation;
};

class RecoveryEngine {
private:
    std::map<std::string, std::map<std::string, int>> physicalStock_;
    std::map<std::string, IncomingDelivery> deliveries_;
    std::vector<DeliveryCorrection> corrections_;
    std::map<std::string, TransferRoute> routes_;
    std::map<std::string, CustomerOrder> orders_;
    std::set<std::string> committedPlanIds_;

    uint64_t computeStateHash() const;
    static bool isHigherRank(const CustomerOrder& a, const CustomerOrder& b);

public:
    void clear();

    void setPhysicalStock(const std::string& warehouseId, const std::string& sku, int qty);
    int getPhysicalStock(const std::string& warehouseId, const std::string& sku) const;
    int getReservedStock(const std::string& warehouseId, const std::string& sku) const;
    int getFreeStock(const std::string& warehouseId, const std::string& sku) const;

    void addRoute(const TransferRoute& route);
    void addOrder(const CustomerOrder& order);
    void registerExpectedDelivery(const IncomingDelivery& delivery);

    bool recordSupplierDelivery(const std::string& deliveryRef,
                                const std::string& warehouseId,
                                const std::string& sku,
                                int actualQty,
                                std::string& message);

    bool correctSupplierDelivery(const std::string& correctionId,
                                 const std::string& deliveryRef,
                                 int newActualQty,
                                 std::string& message);

    std::vector<AffectedOrderInfo> getAffectedOrders() const;

    RecoveryPlan generateRecoveryPreview(const std::string& planId) const;
    bool commitRecoveryPlan(RecoveryPlan& plan, std::string& message);

    bool saveStateAtomic(const std::string& filePath, bool simulateCrashBeforeRename, std::string& error) const;
    bool loadState(const std::string& filePath, std::string& error);

    std::vector<SupervisorRecommendation> analyzeBottlenecks(const RecoveryPlan& plan) const;

    const std::map<std::string, std::map<std::string, int>>& getAllPhysicalStock() const;
    const std::map<std::string, IncomingDelivery>& getAllDeliveries() const;
    const std::vector<DeliveryCorrection>& getAllCorrections() const;
    const std::map<std::string, TransferRoute>& getAllRoutes() const;
    const std::map<std::string, CustomerOrder>& getAllOrders() const;
};

#endif
