#include "StorageManager.h"
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

std::string escapeField(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '|') out += "\\p";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

bool unescapeField(const std::string& s, std::string& out) {
    out.clear();
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\') {
            if (i + 1 >= s.size()) return false;
            char next = s[++i];
            if (next == '\\') out += '\\';
            else if (next == 'p') out += '|';
            else if (next == 'n') out += '\n';
            else if (next == 'r') out += '\r';
            else return false;
        } else {
            out += s[i];
        }
    }
    return true;
}

std::vector<std::string> splitLine(const std::string& line) {
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            cur += line[i];
            cur += line[++i];
        } else if (line[i] == '|') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += line[i];
        }
    }
    parts.push_back(cur);
    return parts;
}

bool parseInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    std::istringstream iss(s);
    char extra;
    return (iss >> out) && !(iss >> extra);
}

bool parseInt64(const std::string& s, int64_t& out) {
    if (s.empty()) return false;
    std::istringstream iss(s);
    char extra;
    return (iss >> out) && !(iss >> extra);
}

}

bool StorageManager::saveState(const std::string& filePath,
                               const InventoryManager& inventory,
                               const TransactionManager& txManager,
                               std::string& error) {
    if (filePath.empty()) {
        error = "Storage path cannot be empty.";
        return false;
    }

    std::string tempPath = filePath + ".tmp";
    std::ofstream out(tempPath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        error = "Cannot open temporary storage file: " + tempPath;
        return false;
    }

    auto products = inventory.getAllProducts();
    const auto& txs = txManager.getAllTransactions();

    out << "NOVATECH_DB|" << FORMAT_VERSION << "\n";
    out << "COUNTS|" << products.size() << "|" << txs.size() << "\n";

    for (const auto& p : products) {
        out << "PROD|"
            << escapeField(p.getId()) << "|"
            << escapeField(p.getName()) << "|"
            << escapeField(p.getCategory()) << "|"
            << p.getUnitPriceMinor() << "|"
            << p.getWarehouseAQty() << "|"
            << p.getWarehouseBQty() << "|"
            << p.getMinThreshold() << "\n";
    }

    for (const auto& tx : txs) {
        out << "TX|"
            << escapeField(tx.getReference()) << "|"
            << escapeField(tx.getProductId()) << "|"
            << tx.getTypeString() << "|"
            << tx.getQuantity() << "|"
            << Product::warehouseToString(tx.getSourceWarehouse()) << "|"
            << Product::warehouseToString(tx.getDestWarehouse()) << "|"
            << tx.getPrevQtyA() << "|"
            << tx.getPrevQtyB() << "|"
            << tx.getUpdatedQtyA() << "|"
            << tx.getUpdatedQtyB() << "|"
            << escapeField(tx.getTimestamp()) << "\n";
    }

    out << "END|" << products.size() << "|" << txs.size() << "\n";
    out.flush();

    if (out.fail() || out.bad()) {
        out.close();
        std::remove(tempPath.c_str());
        error = "Failed while writing storage file.";
        return false;
    }
    out.close();

    std::remove(filePath.c_str());
    if (std::rename(tempPath.c_str(), filePath.c_str()) != 0) {
        std::remove(tempPath.c_str());
        error = "Failed to replace authoritative storage file: " + filePath;
        return false;
    }
    return true;
}

LoadStatus StorageManager::loadState(const std::string& filePath,
                                     InventoryManager& inventory,
                                     TransactionManager& txManager) {
    LoadStatus status;
    std::ifstream in(filePath);
    if (!in.is_open()) {
        status.success = false;
        status.fileMissing = true;
        status.errors.push_back("Storage file not found: " + filePath);
        return status;
    }

    std::string header;
    if (!std::getline(in, header)) {
        status.success = false;
        status.errors.push_back("Storage file is empty or unreadable.");
        return status;
    }

    auto hParts = splitLine(header);
    int version = 0;
    if (hParts.size() != 2 || hParts[0] != "NOVATECH_DB" ||
        !parseInt(hParts[1], version) || version != FORMAT_VERSION) {
        status.success = false;
        status.errors.push_back("Invalid or unsupported storage file header.");
        return status;
    }

    std::string countsLine;
    if (!std::getline(in, countsLine)) {
        status.success = false;
        status.errors.push_back("Missing COUNTS record.");
        return status;
    }

    auto cParts = splitLine(countsLine);
    int expectedProds = 0, expectedTxs = 0;
    if (cParts.size() != 3 || cParts[0] != "COUNTS" ||
        !parseInt(cParts[1], expectedProds) || !parseInt(cParts[2], expectedTxs) ||
        expectedProds < 0 || expectedTxs < 0) {
        status.success = false;
        status.errors.push_back("Malformed COUNTS record.");
        return status;
    }

    InventoryManager tempInv;
    TransactionManager tempTx;
    int loadedProds = 0, loadedTxs = 0;
    bool foundEnd = false;
    int lineNo = 2;

    std::string line;
    while (std::getline(in, line)) {
        lineNo++;
        if (line.empty()) continue;
        auto parts = splitLine(line);

        if (parts[0] == "PROD") {
            if (parts.size() != 8) {
                status.success = false;
                status.errors.push_back("Malformed PROD record at line " + std::to_string(lineNo));
                return status;
            }
            std::string id, name, cat;
            int64_t price = 0;
            int qA = 0, qB = 0, minT = 0;

            if (!unescapeField(parts[1], id) ||
                !unescapeField(parts[2], name) ||
                !unescapeField(parts[3], cat) ||
                !parseInt64(parts[4], price) ||
                !parseInt(parts[5], qA) ||
                !parseInt(parts[6], qB) ||
                !parseInt(parts[7], minT)) {
                status.success = false;
                status.errors.push_back("Invalid PROD field values at line " + std::to_string(lineNo));
                return status;
            }

            try {
                Product p(id, name, cat, price, qA, qB, minT);
                std::string err;
                if (!tempInv.addProduct(p, err)) {
                    status.success = false;
                    status.errors.push_back(err);
                    return status;
                }
                loadedProds++;
            } catch (const std::exception& ex) {
                status.success = false;
                status.errors.push_back(std::string("Product validation failed: ") + ex.what());
                return status;
            }
        } else if (parts[0] == "TX") {
            if (parts.size() != 12) {
                status.success = false;
                status.errors.push_back("Malformed TX record at line " + std::to_string(lineNo));
                return status;
            }
            std::string ref, pid, ts;
            TransactionType tType;
            Warehouse srcWh, dstWh;
            int qty = 0, pA = 0, pB = 0, uA = 0, uB = 0;

            if (!unescapeField(parts[1], ref) ||
                !unescapeField(parts[2], pid) ||
                !Transaction::stringToType(parts[3], tType) ||
                !parseInt(parts[4], qty) ||
                !Product::stringToWarehouse(parts[5], srcWh) ||
                !Product::stringToWarehouse(parts[6], dstWh) ||
                !parseInt(parts[7], pA) ||
                !parseInt(parts[8], pB) ||
                !parseInt(parts[9], uA) ||
                !parseInt(parts[10], uB) ||
                !unescapeField(parts[11], ts)) {
                status.success = false;
                status.errors.push_back("Invalid TX field values at line " + std::to_string(lineNo));
                return status;
            }

            if (!tempInv.productExists(pid)) {
                status.success = false;
                status.errors.push_back("Transaction " + ref + " references nonexistent product " + pid);
                return status;
            }

            try {
                Transaction tx(ref, pid, tType, qty, srcWh, dstWh, pA, pB, uA, uB, ts);
                std::string err;
                if (!tempTx.restoreTransaction(tx, err)) {
                    status.success = false;
                    status.errors.push_back(err);
                    return status;
                }
                loadedTxs++;
            } catch (const std::exception& ex) {
                status.success = false;
                status.errors.push_back(std::string("Transaction validation failed: ") + ex.what());
                return status;
            }
        } else if (parts[0] == "END") {
            int endP = 0, endT = 0;
            if (parts.size() != 3 ||
                !parseInt(parts[1], endP) || !parseInt(parts[2], endT) ||
                endP != loadedProds || endT != loadedTxs ||
                loadedProds != expectedProds || loadedTxs != expectedTxs) {
                status.success = false;
                status.errors.push_back("Incomplete or truncated storage file detected.");
return status;
}
foundEnd = true;
break;
} else {
status.success = false;
status.errors.push_back("Unknown record type at line " + std::to_string(lineNo));
return status;
}
}
if (!foundEnd) {
status.success = false;
status.errors.push_back("Missing END marker; storage file may be damaged.");
return status;
}
inventory = std::move(tempInv);
txManager = std::move(tempTx);
return status;
}