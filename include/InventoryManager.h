#ifndef INVENTORY_MANAGER_H
#define INVENTORY_MANAGER_H

#include "Product.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct InventoryMetrics {
    int totalProducts = 0;
    int64_t totalAvailableUnits = 0;
    int inStockCount = 0;
    int lowStockCount = 0;
    int outOfStockCount = 0;
    int64_t totalValueMinor = 0;
    int64_t warehouseAValueMinor = 0;
    int64_t warehouseBValueMinor = 0;
    bool hasHoldings = false;
    std::string highestHoldingId;
    std::string highestHoldingName;
    int64_t highestHoldingValueMinor = 0;
    std::string lowestHoldingId;
    std::string lowestHoldingName;
    int64_t lowestHoldingValueMinor = 0;
    bool overflowDetected = false;
};

class InventoryManager {
private:
    std::unordered_map<std::string, Product> products_;
    std::vector<std::string> insertionOrder_;

public:
    bool addProduct(const Product& product, std::string& error);
    bool updateProduct(const std::string& id,
                       const std::string& name,
                       const std::string& category,
                       int64_t unitPriceMinor,
                       int minThreshold,
                       std::string& error);

    Product* findProductByIdMutable(const std::string& id);
    const Product* findProductById(const std::string& id) const;
    bool productExists(const std::string& id) const;

    std::vector<Product> getAllProducts() const;
    std::vector<Product> searchByName(const std::string& query) const;
    std::vector<Product> getLowStockProducts() const;
    std::vector<Product> getOutOfStockProducts() const;

    InventoryMetrics calculateMetrics() const;
    void clear();
};

#endif
