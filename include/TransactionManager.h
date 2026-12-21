#ifndef TRANSACTION_MANAGER_H
#define TRANSACTION_MANAGER_H

#include "InventoryManager.h"
#include "Transaction.h"
#include <string>
#include <unordered_set>
#include <vector>

class TransactionManager {
private:
    std::vector<Transaction> transactions_;
    std::unordered_set<std::string> usedReferences_;
    int nextAutoRefNum_ = 1;

    std::string generateNextReference();

public:
    bool recordStockIn(InventoryManager& inventory,
                       const std::string& productId,
                       Warehouse destWarehouse,
                       int quantity,
                       const std::string& customRef,
                       std::string& outRef,
                       std::string& error);

    bool recordStockOut(InventoryManager& inventory,
                        const std::string& productId,
                        Warehouse sourceWarehouse,
                        int quantity,
                        const std::string& customRef,
                        std::string& outRef,
                        std::string& error);

    bool recordTransfer(InventoryManager& inventory,
                        const std::string& productId,
                        Warehouse sourceWarehouse,
                        Warehouse destWarehouse,
                        int quantity,
                        const std::string& customRef,
                        std::string& outRef,
                        std::string& error);

    const std::vector<Transaction>& getAllTransactions() const;
    std::vector<Transaction> getRecentTransactions(size_t limit) const;
    bool referenceExists(const std::string& ref) const;

    void clear();
    bool restoreTransaction(const Transaction& tx, std::string& error);
};

#endif
