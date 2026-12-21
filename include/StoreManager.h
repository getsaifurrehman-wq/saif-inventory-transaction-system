#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include "InventoryManager.h"
#include "TransactionManager.h"
#include <string>
#include <vector>

struct LoadStatus {
    bool success = true;
    bool fileMissing = false;
    std::vector<std::string> errors;
};

class StorageManager {
public:
    static constexpr int FORMAT_VERSION = 1;

    static bool saveState(const std::string& filePath,
                          const InventoryManager& inventory,
                          const TransactionManager& txManager,
                          std::string& error);

    static LoadStatus loadState(const std::string& filePath,
                                InventoryManager& inventory,
                                TransactionManager& txManager);
};

#endif
