#ifndef TRANSACTION_H
#define TRANSACTION_H

#include "Product.h"
#include <string>

enum class TransactionType {
    StockIn,
    StockOut,
    WarehouseTransfer
};

class Transaction {
private:
    std::string reference_;
    std::string productId_;
    TransactionType type_;
    int quantity_;
    Warehouse sourceWarehouse_;
    Warehouse destWarehouse_;
    std::string timestamp_;
    int prevQtyA_;
    int prevQtyB_;
    int updatedQtyA_;
    int updatedQtyB_;

public:
    Transaction(const std::string& reference,
                const std::string& productId,
                TransactionType type,
                int quantity,
                Warehouse sourceWarehouse,
                Warehouse destWarehouse,
                int prevQtyA,
                int prevQtyB,
                int updatedQtyA,
                int updatedQtyB,
                const std::string& timestamp = "");

    const std::string& getReference() const;
    const std::string& getProductId() const;
    TransactionType getType() const;
    std::string getTypeString() const;
    int getQuantity() const;
    Warehouse getSourceWarehouse() const;
    Warehouse getDestWarehouse() const;
    const std::string& getTimestamp() const;
    int getPrevQtyA() const;
    int getPrevQtyB() const;
    int getUpdatedQtyA() const;
    int getUpdatedQtyB() const;

    static std::string currentTimestamp();
    static std::string typeToString(TransactionType type);
    static bool stringToType(const std::string& str, TransactionType& outType);
};

#endif
