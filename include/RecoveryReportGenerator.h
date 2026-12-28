#ifndef RECOVERY_REPORT_GENERATOR_H
#define RECOVERY_REPORT_GENERATOR_H

#include "RecoveryEngine.h"
#include <string>

class RecoveryReportGenerator {
public:
    static bool generateHtmlReport(const std::string& htmlPath,
                                   const std::string& cssFileName,
                                   const RecoveryEngine& engine,
                                   const RecoveryPlan& plan,
                                   std::string& error);
};

#endif
