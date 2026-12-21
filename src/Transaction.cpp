#include "Transaction.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

Transaction::Transaction(const std::string& reference,
                         const std::string& productId,
                         TransactionType type,
                         int quantity,
                         Warehouse sourceWarehouse,
                         Warehouse destWarehouse,
                         int prevQtyA,
                         int prevQtyB,
                         int updatedQtyA,
                         int updatedQtyB,
                         const std::string& timestamp)
    : reference_(reference),
      productId_(productId),
      type_(type),
      quantity_(quantity),
      sourceWarehouse_(sourceWarehouse),
      destWarehouse_(destWarehouse),
      timestamp_(timestamp.empty() ? currentTimestamp() : timestamp),
      prevQtyA_(prevQtyA),
      prevQtyB_(prevQtyB),
      updatedQtyA_(updatedQtyA),
      updatedQtyB_(updatedQtyB) {
    if (reference_.empty() || productId_.empty()) {
        throw std::invalid_argument("Transaction reference and product ID cannot be empty.");
    }
    if (quantity_ <= 0) {
        throw std::invalid_argument("Transaction quantity must be positive.");
    }
}

const std::string& Transaction::getReference() const { return reference_; }
const std::string& Transaction::getProductId() const { return productId_; }
TransactionType Transaction::getType() const { return type_; }
std::string Transaction::getTypeString() const { return typeToString(type_); }
int Transaction::getQuantity() const { return quantity_; }
Warehouse Transaction::getSourceWarehouse() const { return sourceWarehouse_; }
Warehouse Transaction::getDestWarehouse() const { return destWarehouse_; }
const std::string& Transaction::getTimestamp() const { return timestamp_; }
int Transaction::getPrevQtyA() const { return prevQtyA_; }
int Transaction::getPrevQtyB() const { return prevQtyB_; }
int Transaction::getUpdatedQtyA() const { return updatedQtyA_; }
int Transaction::getUpdatedQtyB() const { return updatedQtyB_; }

std::string Transaction::currentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &nowTime);
#else
    localtime_r(&nowTime, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

std::string Transaction::typeToString(TransactionType type) {
    switch (type) {
        case TransactionType::StockIn:           return "STOCK_IN";
        case TransactionType::StockOut:          return "STOCK_OUT";
        case TransactionType::WarehouseTransfer: return "TRANSFER";
    }
    return "UNKNOWN";
}

bool Transaction::stringToType(const std::string& str, TransactionType& outType) {
    if (str == "STOCK_IN") {
        outType = TransactionType::StockIn;
        return true;
    }
    if (str == "STOCK_OUT") {
        outType = TransactionType::StockOut;
        return true;
    }
    if (str == "TRANSFER") {
        outType = TransactionType::WarehouseTransfer;
        return true;
    }
    return false;
}
