#ifndef PRODUCT_H
#define PRODUCT_H

#include <cstdint>
#include <string>

enum class StockStatus {
    OutOfStock,
    LowStock,
    InStock
};

enum class Warehouse {
    None,
    WarehouseA,
    WarehouseB
};

class Product {
private:
    std::string id_;
    std::string name_;
    std::string category_;
    int64_t unitPriceMinor_;
    int warehouseAQty_;
    int warehouseBQty_;
    int minThreshold_;

public:
    Product(const std::string& id,
            const std::string& name,
            const std::string& category,
            int64_t unitPriceMinor,
            int warehouseAQty,
            int warehouseBQty,
            int minThreshold);

    const std::string& getId() const;
    const std::string& getName() const;
    const std::string& getCategory() const;
    int64_t getUnitPriceMinor() const;
    int getWarehouseAQty() const;
    int getWarehouseBQty() const;
    int getTotalQty() const;
    int getMinThreshold() const;

    StockStatus getStockStatus() const;
    std::string getStockStatusString() const;
    bool hasWarehouseShortage() const;

    bool updateInfo(const std::string& name,
                    const std::string& category,
                    int64_t unitPriceMinor,
                    int minThreshold);

    bool setWarehouseQuantities(int newQtyA, int newQtyB);

    static std::string warehouseToString(Warehouse wh);
    static bool stringToWarehouse(const std::string& str, Warehouse& outWh);
};

#endif
