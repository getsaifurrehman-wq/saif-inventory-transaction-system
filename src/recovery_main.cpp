#include "RecoveryEngine.h"
#include "RecoveryReportGenerator.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {
bool loadFixtureFile(const std::string& path, RecoveryEngine& engine, std::string& error) {
    std::ifstream in(path);
    if (!in.is_open()) {
        error = "Could not open fixture file: " + path;
        return false;
    }
    engine.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> p;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) {
            p.push_back(item);
        }
        if (p.empty()) continue;

        if (p[0] == "STOCK" && p.size() == 4) {
            engine.setPhysicalStock(p[1], p[2], std::stoi(p[3]));
        } else if (p[0] == "DELIVERY" && p.size() == 5) {
            IncomingDelivery d{p[1], p[2], p[3], std::stoi(p[4]), 0, false};
            engine.registerExpectedDelivery(d);
        } else if (p[0] == "ROUTE" && p.size() == 6) {
            TransferRoute r{p[1], p[2], p[3], std::stoi(p[4]), std::stoi(p[5]), 0};
            engine.addRoute(r);
        } else if (p[0] == "ORDER" && p.size() == 5) {
            CustomerOrder o;
            o.orderId = p[1];
            o.priorityTier = std::stoi(p[2]);
            o.dispatchTime = std::stoll(p[3]);
            o.dispatchWarehouse = p[4];
            o.status = OrderStatus::Pending;
            engine.addOrder(o);
        } else if (p[0] == "REQ" && p.size() == 4) {
            auto orders = engine.getAllOrders();
            if (orders.count(p[1])) {
                CustomerOrder o = orders.at(p[1]);
                o.requiredBySku[p[2]] = std::stoi(p[3]);
                engine.addOrder(o);
            }
        } else if (p[0] == "RES" && p.size() == 4) {
            auto orders = engine.getAllOrders();
            if (orders.count(p[1])) {
                CustomerOrder o = orders.at(p[1]);
                o.reservedBySku[p[2]] = std::stoi(p[3]);
                engine.addOrder(o);
            }
        }
    }
    return true;
}
}

int main(int argc, char* argv[]) {
    std::string fixturePath = (argc > 1) ? argv[1] : "data/customer_case.txt";
    std::string deliveryRef = (argc > 2) ? argv[2] : "DEL-001";
    std::string warehouseId = (argc > 3) ? argv[3] : "A";
    std::string sku = (argc > 4) ? argv[4] : "SKU-100";
    int actualQty = (argc > 5) ? std::stoi(argv[5]) : 2;

    RecoveryEngine engine;
    std::string err;
    if (!loadFixtureFile(fixturePath, engine, err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    std::string msg;
    if (!engine.recordSupplierDelivery(deliveryRef, warehouseId, sku, actualQty, msg)) {
        std::cerr << "Delivery error: " << msg << "\n";
        return 1;
    }
    std::cout << msg << "\n\n";

    auto affected = engine.getAffectedOrders();
    std::cout << "Affected Orders (" << affected.size() << "):\n";
    for (const auto& a : affected) {
        std::cout << " - " << a.orderId << " (Tier " << a.priorityTier << ", WH " << a.dispatchWarehouse << "): ";
        for (const auto& s : a.shortageBySku) {
            std::cout << s.first << " short by " << s.second << " ";
        }
        std::cout << "\n";
    }

    RecoveryPlan preview = engine.generateRecoveryPreview("PLAN-001");
    std::cout << "\n" << preview.summaryMessage << "\n";
    for (const auto& log : preview.decisionLogs) {
        std::cout << " * " << log << "\n";
    }

    if (!engine.commitRecoveryPlan(preview, msg)) {
        std::cerr << "Commit failed: " << msg << "\n";
        return 1;
    }
    std::cout << "\n" << msg << "\n";

    if (!RecoveryReportGenerator::generateHtmlReport("reports/recovery_dashboard.html",
                                                       "recovery_dashboard.css",
                                                       engine,
                                                       preview,
                                                       err)) {
        std::cerr << "Report error: " << err << "\n";
        return 1;
    }
    std::cout << "Generated HTML report at reports/recovery_dashboard.html\n";
    return 0;
}
