#ifndef REPORT_GENERATOR_H
#define REPORT_GENERATOR_H

#include "DecisionEngine.h"
#include "InventoryManager.h"
#include "TransactionManager.h"
#include <string>

class ReportGenerator {
public:
    static std::string escapeHtml(const std::string& raw);

    static bool generateDashboardReport(const std::string& htmlPath,
                                        const std::string& cssPath,
                                        const InventoryManager& inventory,
                                        const TransactionManager& txManager,
                                        std::string& error);
};

#endif
