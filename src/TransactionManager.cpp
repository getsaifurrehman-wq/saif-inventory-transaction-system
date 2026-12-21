#include "TransactionManager.h"
#include <iomanip>
#include <limits>
#include <sstream>

std::string TransactionManager::generateNextReference() {
    while (true) {
        std::ostringstream oss;
        oss << "TXN-" << std::setw(4) << std::setfill('0') << nextAutoRefNum_++;
        std::string candidate = oss.str();
        if (usedReferences_.find(candidate) == usedReferences_.end()) {
            return candidate;
        }
    }
}

bool TransactionManager::recordStockIn(InventoryManager& inventory,
                                       const std::string& productId,
                                       Warehouse destWarehouse,
                                       int quantity,
                                       const std::string& customRef,
                                       std::string& outRef,
                                       std::string& error) {
    if (quantity <= 0) {
        error = "Quantity must be a positive whole number.";
        return false;
    }
    if (destWarehouse != Warehouse::WarehouseA && destWarehouse != Warehouse::WarehouseB) {
        error = "Invalid destination warehouse.";
        return false;
    }
    Product* p = inventory.findProductByIdMutable(productId);
    if (!p) {
        error = "Product not found: " + productId;
        return false;
    }

    std::string ref = customRef.empty() ? generateNextReference() : customRef;
    if (usedReferences_.find(ref) != usedReferences_.end()) {
        error = "Duplicate transaction reference: " + ref;
        return false;
    }

    int prevA = p->getWarehouseAQty();
    int prevB = p->getWarehouseBQty();
    int newA = prevA;
    int newB = prevB;

    if (destWarehouse == Warehouse::WarehouseA) {
        if (prevA > std::numeric_limits<int>::max() - quantity) {
            error = "Stock quantity overflow in Warehouse A.";
            return false;
        }
        newA += quantity;
    } else {
        if (prevB > std::numeric_limits<int>::max() - quantity) {
            error = "Stock quantity overflow in Warehouse B.";
            return false;
        }
        newB += quantity;
    }

    p->setWarehouseQuantities(newA, newB);
    usedReferences_.insert(ref);
    outRef = ref;
    transactions_.emplace_back(ref, productId, TransactionType::StockIn, quantity,
                               Warehouse::None, destWarehouse,
                               prevA, prevB, newA, newB, "");
    return true;
}

bool TransactionManager::recordStockOut(InventoryManager& inventory,
                                        const std::string& productId,
                                        Warehouse sourceWarehouse,
                                        int quantity,
                                        const std::string& customRef,
                                        std::string& outRef,
                                        std::string& error) {
    if (quantity <= 0) {
        error = "Quantity must be a positive whole number.";
        return false;
    }
    if (sourceWarehouse != Warehouse::WarehouseA && sourceWarehouse != Warehouse::WarehouseB) {
        error = "Invalid source warehouse.";
        return false;
    }
    Product* p = inventory.findProductByIdMutable(productId);
    if (!p) {
        error = "Product not found: " + productId;
        return false;
    }

    int prevA = p->getWarehouseAQty();
    int prevB = p->getWarehouseBQty();
    int available = (sourceWarehouse == Warehouse::WarehouseA) ? prevA : prevB;

    if (quantity > available) {
        error = "Insufficient stock in " + Product::warehouseToString(sourceWarehouse) +
                " (available: " + std::to_string(available) + ").";
        return false;
    }

    std::string ref = customRef.empty() ? generateNextReference() : customRef;
    if (usedReferences_.find(ref) != usedReferences_.end()) {
        error = "Duplicate transaction reference: " + ref;
        return false;
    }

    int newA = (sourceWarehouse == Warehouse::WarehouseA) ? (prevA - quantity) : prevA;
    int newB = (sourceWarehouse == Warehouse::WarehouseB) ? (prevB - quantity) : prevB;

    p->setWarehouseQuantities(newA, newB);
    usedReferences_.insert(ref);
    outRef = ref;
    transactions_.emplace_back(ref, productId, TransactionType::StockOut, quantity,
                               sourceWarehouse, Warehouse::None,
                               prevA, prevB, newA, newB, "");
    return true;
}

bool TransactionManager::recordTransfer(InventoryManager& inventory,
                                        const std::string& productId,
                                        Warehouse sourceWarehouse,
                                        Warehouse destWarehouse,
                                        int quantity,
                                        const std::string& customRef,
                                        std::string& outRef,
                                        std::string& error) {
    if (quantity <= 0) {
        error = "Transfer quantity must be a positive whole number.";
        return false;
    }
    if ((sourceWarehouse != Warehouse::WarehouseA && sourceWarehouse != Warehouse::WarehouseB) ||
        (destWarehouse != Warehouse::WarehouseA && destWarehouse != Warehouse::WarehouseB)) {
        error = "Invalid warehouse selection for transfer.";
        return false;
    }
    if (sourceWarehouse == destWarehouse) {
        error = "Source and destination warehouses must be different.";
        return false;
    }
    Product* p = inventory.findProductByIdMutable(productId);
    if (!p) {
        error = "Product not found: " + productId;
        return false;
    }

    int prevA = p->getWarehouseAQty();
    int prevB = p->getWarehouseBQty();
    int sourceAvail = (sourceWarehouse == Warehouse::WarehouseA) ? prevA : prevB;
    int destAvail = (destWarehouse == Warehouse::WarehouseA) ? prevA : prevB;

    if (quantity > sourceAvail) {
        error = "Transfer failed: insufficient stock in " +
                Product::warehouseToString(sourceWarehouse) +
                " (available: " + std::to_string(sourceAvail) + ").";
        return false;
    }
    if (destAvail > std::numeric_limits<int>::max() - quantity) {
        error = "Transfer failed: destination warehouse overflow.";
        return false;
    }

    std::string ref = customRef.empty() ? generateNextReference() : customRef;
    if (usedReferences_.find(ref) != usedReferences_.end()) {
        error = "Duplicate transaction reference: " + ref;
        return false;
    }

    int newA = prevA;
    int newB = prevB;
    if (sourceWarehouse == Warehouse::WarehouseA) {
        newA -= quantity;
        newB += quantity;
    } else {
        newB -= quantity;
        newA += quantity;
    }

    p->setWarehouseQuantities(newA, newB);
    usedReferences_.insert(ref);
    outRef = ref;
    transactions_.emplace_back(ref, productId, TransactionType::WarehouseTransfer, quantity,
                               sourceWarehouse, destWarehouse,
                               prevA, prevB, newA, newB, "");
    return true;
}

const std::vector<Transaction>& TransactionManager::getAllTransactions() const {
    return transactions_;
}

std::vector<Transaction> TransactionManager::getRecentTransactions(size_t limit) const {
    std::vector<Transaction> result;
    if (transactions_.empty() || limit == 0) return result;
    size_t start = (transactions_.size() > limit) ? (transactions_.size() - limit) : 0;
    for (size_t i = transactions_.size(); i > start; --i) {
        result.push_back(transactions_[i - 1]);
    }
    return result;
}

bool TransactionManager::referenceExists(const std::string& ref) const {
    return usedReferences_.find(ref) != usedReferences_.end();
}

void TransactionManager::clear() {
    transactions_.clear();
    usedReferences_.clear();
    nextAutoRefNum_ = 1;
}

bool TransactionManager::restoreTransaction(const Transaction& tx, std::string& error) {
    if (usedReferences_.find(tx.getReference()) != usedReferences_.end()) {
        error = "Duplicate transaction reference in storage: " + tx.getReference();
        return false;
    }
    usedReferences_.insert(tx.getReference());
    transactions_.push_back(tx);

    if (tx.getReference().rfind("TXN-", 0) == 0 && tx.getReference().size() > 4) {
        try {
            int num = std::stoi(tx.getReference().substr(4));
            if (num >= nextAutoRefNum_) {
                nextAutoRefNum_ = num + 1;
            }
        } catch (...) {
        }
    }
    return true;
}
