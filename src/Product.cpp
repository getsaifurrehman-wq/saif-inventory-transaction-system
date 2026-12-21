#include "Product.h"
#include <stdexcept>

Product::Product(const std::string& id,
                 const std::string& name,
                 const std::string& category,
                 int64_t unitPriceMinor,
                 int warehouseAQty,
                 int warehouseBQty,
                 int minThreshold)
    : id_(id),
      name_(name),
      category_(category),
      unitPriceMinor_(unitPriceMinor),
      warehouseAQty_(warehouseAQty),
      warehouseBQty_(warehouseBQty),
      minThreshold_(minThreshold) {
    if (id_.empty() || name_.empty() || category_.empty()) {
        throw std::invalid_argument("Product ID, name, and category cannot be empty.");
    }
    if (unitPriceMinor_ < 0) {
        throw std::invalid_argument("Unit price cannot be negative.");
    }
    if (warehouseAQty_ < 0 || warehouseBQty_ < 0) {
        throw std::invalid_argument("Warehouse quantities cannot be negative.");
    }
    if (minThreshold_ < 0) {
        throw std::invalid_argument("Minimum threshold cannot be negative.");
    }
}

const std::string& Product::getId() const { return id_; }
const std::string& Product::getName() const { return name_; }
const std::string& Product::getCategory() const { return category_; }
int64_t Product::getUnitPriceMinor() const { return unitPriceMinor_; }
int Product::getWarehouseAQty() const { return warehouseAQty_; }
int Product::getWarehouseBQty() const { return warehouseBQty_; }
int Product::getTotalQty() const { return warehouseAQty_ + warehouseBQty_; }
int Product::getMinThreshold() const { return minThreshold_; }

StockStatus Product::getStockStatus() const {
    int total = getTotalQty();
    if (total == 0) return StockStatus::OutOfStock;
    if (total < minThreshold_) return StockStatus::LowStock;
    return StockStatus::InStock;
}

std::string Product::getStockStatusString() const {
    switch (getStockStatus()) {
        case StockStatus::OutOfStock: return "Out of Stock";
        case StockStatus::LowStock:   return "Low Stock";
        case StockStatus::InStock:    return "In Stock";
    }
    return "Unknown";
}

bool Product::hasWarehouseShortage() const {
    int perWhMin = (minThreshold_ + 1) / 2;
    return (warehouseAQty_ < perWhMin) || (warehouseBQty_ < perWhMin);
}

bool Product::updateInfo(const std::string& name,
                         const std::string& category,
                         int64_t unitPriceMinor,
                         int minThreshold) {
    if (name.empty() || category.empty() || unitPriceMinor < 0 || minThreshold < 0) {
        return false;
    }
    name_ = name;
    category_ = category;
    unitPriceMinor_ = unitPriceMinor;
    minThreshold_ = minThreshold;
    return true;
}

bool Product::setWarehouseQuantities(int newQtyA, int newQtyB) {
    if (newQtyA < 0 || newQtyB < 0) return false;
    warehouseAQty_ = newQtyA;
    warehouseBQty_ = newQtyB;
    return true;
}

std::string Product::warehouseToString(Warehouse wh) {
    switch (wh) {
        case Warehouse::WarehouseA: return "Warehouse A";
        case Warehouse::WarehouseB: return "Warehouse B";
        case Warehouse::None:       return "-";
    }
    return "-";
}

bool Product::stringToWarehouse(const std::string& str, Warehouse& outWh) {
    if (str == "A" || str == "a" || str == "Warehouse A") {
        outWh = Warehouse::WarehouseA;
        return true;
    }
    if (str == "B" || str == "b" || str == "Warehouse B") {
        outWh = Warehouse::WarehouseB;
        return true;
    }
    if (str == "-" || str == "None") {
        outWh = Warehouse::None;
        return true;
    }
    return false;
}
