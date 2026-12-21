#include "InventoryManager.h"
#include "Money.h"
#include <algorithm>
#include <cctype>

namespace {
std::string toLowerStr(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}
}

bool InventoryManager::addProduct(const Product& product, std::string& error) {
    if (products_.find(product.getId()) != products_.end()) {
        error = "Duplicate product ID: " + product.getId();
        return false;
    }
    products_.emplace(product.getId(), product);
    insertionOrder_.push_back(product.getId());
    return true;
}

bool InventoryManager::updateProduct(const std::string& id,
                                     const std::string& name,
                                     const std::string& category,
                                     int64_t unitPriceMinor,
                                     int minThreshold,
                                     std::string& error) {
    Product* p = findProductByIdMutable(id);
    if (!p) {
        error = "Product ID not found: " + id;
        return false;
    }
    if (!p->updateInfo(name, category, unitPriceMinor, minThreshold)) {
        error = "Invalid product information provided.";
        return false;
    }
    return true;
}

Product* InventoryManager::findProductByIdMutable(const std::string& id) {
    auto it = products_.find(id);
    return (it == products_.end()) ? nullptr : &it->second;
}

const Product* InventoryManager::findProductById(const std::string& id) const {
    auto it = products_.find(id);
    return (it == products_.end()) ? nullptr : &it->second;
}

bool InventoryManager::productExists(const std::string& id) const {
    return products_.find(id) != products_.end();
}

std::vector<Product> InventoryManager::getAllProducts() const {
    std::vector<Product> result;
    result.reserve(insertionOrder_.size());
    for (const auto& id : insertionOrder_) {
        auto it = products_.find(id);
        if (it != products_.end()) {
            result.push_back(it->second);
        }
    }
    return result;
}

std::vector<Product> InventoryManager::searchByName(const std::string& query) const {
    std::vector<Product> result;
    std::string q = toLowerStr(query);
    if (q.empty()) return result;

    for (const auto& id : insertionOrder_) {
        auto it = products_.find(id);
        if (it != products_.end()) {
            if (toLowerStr(it->second.getName()).find(q) != std::string::npos) {
                result.push_back(it->second);
            }
        }
    }
    return result;
}

std::vector<Product> InventoryManager::getLowStockProducts() const {
    std::vector<Product> result;
    for (const auto& id : insertionOrder_) {
        auto it = products_.find(id);
        if (it != products_.end() && it->second.getStockStatus() == StockStatus::LowStock) {
            result.push_back(it->second);
        }
    }
    return result;
}

std::vector<Product> InventoryManager::getOutOfStockProducts() const {
    std::vector<Product> result;
    for (const auto& id : insertionOrder_) {
        auto it = products_.find(id);
        if (it != products_.end() && it->second.getStockStatus() == StockStatus::OutOfStock) {
            result.push_back(it->second);
        }
    }
    return result;
}

InventoryMetrics InventoryManager::calculateMetrics() const {
    InventoryMetrics m;
    for (const auto& id : insertionOrder_) {
        auto it = products_.find(id);
        if (it == products_.end()) continue;
        const Product& p = it->second;

        m.totalProducts++;
        m.totalAvailableUnits += p.getTotalQty();

        StockStatus st = p.getStockStatus();
        if (st == StockStatus::InStock) m.inStockCount++;
        else if (st == StockStatus::LowStock) m.lowStockCount++;
        else m.outOfStockCount++;

        int64_t valA = 0, valB = 0, valTotal = 0;
        if (!Money::safeMultiply(p.getUnitPriceMinor(), p.getWarehouseAQty(), valA) ||
            !Money::safeMultiply(p.getUnitPriceMinor(), p.getWarehouseBQty(), valB) ||
            !Money::safeAdd(valA, valB, valTotal) ||
            !Money::safeAdd(m.warehouseAValueMinor, valA, m.warehouseAValueMinor) ||
            !Money::safeAdd(m.warehouseBValueMinor, valB, m.warehouseBValueMinor) ||
            !Money::safeAdd(m.totalValueMinor, valTotal, m.totalValueMinor)) {
            m.overflowDetected = true;
        }

        if (!m.hasHoldings) {
            m.hasHoldings = true;
            m.highestHoldingId = p.getId();
            m.highestHoldingName = p.getName();
            m.highestHoldingValueMinor = valTotal;
            m.lowestHoldingId = p.getId();
            m.lowestHoldingName = p.getName();
            m.lowestHoldingValueMinor = valTotal;
        } else {
            if (valTotal > m.highestHoldingValueMinor) {
                m.highestHoldingId = p.getId();
                m.highestHoldingName = p.getName();
                m.highestHoldingValueMinor = valTotal;
            }
            if (valTotal < m.lowestHoldingValueMinor) {
                m.lowestHoldingId = p.getId();
                m.lowestHoldingName = p.getName();
                m.lowestHoldingValueMinor = valTotal;
            }
        }
    }
    return m;
}

void InventoryManager::clear() {
    products_.clear();
    insertionOrder_.clear();
}
