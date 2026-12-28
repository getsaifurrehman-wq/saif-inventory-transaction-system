#include "RecoveryReportGenerator.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
std::string escapeHtml(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c; break;
        }
    }
    return out;
}
}

bool RecoveryReportGenerator::generateHtmlReport(const std::string& htmlPath,
                                                 const std::string& cssFileName,
                                                 const RecoveryEngine& engine,
                                                 const RecoveryPlan& plan,
                                                 std::string& error) {
    std::filesystem::path p(htmlPath);
    std::filesystem::path dir = p.parent_path();
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
    }

    std::string cssPath = dir.empty() ? cssFileName : (dir / cssFileName).string();
    std::ofstream cssOut(cssPath, std::ios::trunc);
    if (!cssOut.is_open()) { error = "Failed to open CSS file."; return false; }

    cssOut << "body { font-family: 'Segoe UI', sans-serif; background: #f4f6f9; color: #1e293b; margin: 0; padding: 24px; }\n"
           << ".container { max-width: 1180px; margin: 0 auto; }\n"
           << ".header { background: #0f172a; color: #f8fafc; padding: 24px; border-radius: 10px; margin-bottom: 24px; }\n"
           << ".grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(220px, 1fr)); gap: 16px; margin-bottom: 24px; }\n"
           << ".card { background: #fff; padding: 18px; border-radius: 10px; box-shadow: 0 1px 3px rgba(0,0,0,0.08); border-left: 4px solid #3b82f6; }\n"
           << ".card.safe { border-left-color: #10b981; } .card.warn { border-left-color: #ef4444; }\n"
           << ".val { font-size: 26px; font-weight: 700; }\n"
           << ".section { background: #fff; padding: 20px; border-radius: 10px; box-shadow: 0 1px 3px rgba(0,0,0,0.08); margin-bottom: 24px; }\n"
           << "table { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: 14px; }\n"
           << "th, td { text-align: left; padding: 10px 12px; border-bottom: 1px solid #e2e8f0; }\n"
           << ".badge { display: inline-block; padding: 3px 10px; border-radius: 999px; font-size: 12px; font-weight: 600; }\n"
           << ".badge-safe { background: #d1fae5; color: #065f46; } .badge-back { background: #fee2e2; color: #991b1b; } .badge-short { background: #fef3c7; color: #92400e; }\n"
           << ".chain-item { background: #f8fafc; border-left: 3px solid #6366f1; padding: 10px 14px; margin-bottom: 8px; }\n"
           << ".advisor-item { background: #fffbeb; border-left: 3px solid #f59e0b; padding: 10px 14px; margin-bottom: 8px; }\n"
           << ".log-list { font-family: Consolas, monospace; font-size: 13px; background: #0f172a; color: #e2e8f0; padding: 14px; border-radius: 6px; }\n";
    cssOut.close();

    std::ofstream htmlOut(htmlPath, std::ios::trunc);
    if (!htmlOut.is_open()) { error = "Failed to open HTML file."; return false; }

    int safeOrders = 0, backOrders = 0;
    for (const auto& kv : plan.proposedOrders) {
        if (kv.second.status == OrderStatus::Safe) safeOrders++;
        else if (kv.second.status == OrderStatus::Backordered) backOrders++;
    }
    auto recommendations = engine.analyzeBottlenecks(plan);
    htmlOut << "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>SAIF-008 Recovery Report</title>"
            << "<link rel='stylesheet' href='" << escapeHtml(cssFileName) << "'></head><body><div class='container'>"
            << "<div class='header'><h1>SAIF-008 Warehouse Order Recovery Report</h1>"
            << "<p>Plan ID: <strong>" << escapeHtml(plan.planId) << "</strong> | Status: <strong>"
            << (plan.committed ? "COMMITTED" : "PREVIEW") << "</strong> | " << escapeHtml(plan.summaryMessage) << "</p></div>"
            << "<div class='grid'>"
            << "<div class='card safe'><h3>Safe to Ship</h3><div class='val'>" << safeOrders << "</div></div>"
            << "<div class='card warn'><h3>Backordered</h3><div class='val'>" << backOrders << "</div></div>"
            << "<div class='card'><h3>Transfers</h3><div class='val'>" << plan.transfers.size() << "</div></div>"
            << "<div class='card'><h3>Displacements</h3><div class='val'>" << plan.displacementChain.size() << "</div></div></div>";

    htmlOut << "<div class='section'><h2>1. Supplier Deliveries (Expected vs. Received)</h2><table><thead><tr>"
            << "<th>Delivery Ref</th><th>Warehouse</th><th>SKU</th><th>Expected</th><th>Received</th><th>Variance</th></tr></thead><tbody>";
    for (const auto& kv : engine.getAllDeliveries()) {
        const auto& d = kv.second;
        int diff = d.actualQty - d.expectedQty;
        htmlOut << "<tr><td>" << escapeHtml(d.deliveryRef) << "</td><td>" << escapeHtml(d.warehouseId)
                << "</td><td>" << escapeHtml(d.sku) << "</td><td>" << d.expectedQty << "</td><td>" << d.actualQty << "</td><td>"
                << (diff < 0 ? "<span class='badge badge-short'>" + std::to_string(diff) + " (Short)</span>"
                             : "<span class='badge badge-safe'>+" + std::to_string(diff) + "</span>") << "</td></tr>";
    }
    htmlOut << "</tbody></table></div>";

    htmlOut << "<div class='section'><h2>2. Customer Order Recovery Status</h2><table><thead><tr>"
            << "<th>Order ID</th><th>Tier</th><th>Deadline</th><th>Warehouse</th><th>SKU Coverage</th><th>Status</th></tr></thead><tbody>";
    for (const auto& kv : plan.proposedOrders) {
        const auto& o = kv.second;
        htmlOut << "<tr><td><strong>" << escapeHtml(o.orderId) << "</strong></td><td>Tier " << o.priorityTier
                << "</td><td>" << o.dispatchTime << " mins</td><td>" << escapeHtml(o.dispatchWarehouse) << "</td><td>";
        for (const auto& rq : o.requiredBySku) htmlOut << escapeHtml(rq.first) << ": " << o.getReserved(rq.first) << "/" << rq.second << " ";
        htmlOut << "</td><td>" << (o.status == OrderStatus::Safe ? "<span class='badge badge-safe'>SAFE TO SHIP</span>"
                                                                  : "<span class='badge badge-back'>BACKORDERED</span>") << "</td></tr>";
    }
    htmlOut << "</tbody></table></div>";

    htmlOut << "<div class='section'><h2>3. Post-Recovery Stock & Route Capacity</h2><table><thead><tr>"
            << "<th>Warehouse</th><th>SKU</th><th>Physical</th><th>Reserved</th><th>Free Remaining</th></tr></thead><tbody>";
    for (const auto& wh : plan.proposedPhysicalStock) {
        for (const auto& sk : wh.second) {
            int res = 0;
            for (const auto& okv : plan.proposedOrders)
                if (okv.second.dispatchWarehouse == wh.first && okv.second.status != OrderStatus::Backordered)
                    res += okv.second.getReserved(sk.first);
            int freeQty = (sk.second > res) ? (sk.second - res) : 0;
            htmlOut << "<tr><td>" << escapeHtml(wh.first) << "</td><td>" << escapeHtml(sk.first)
                    << "</td><td>" << sk.second << "</td><td>" << res << "</td><td><strong>" << freeQty << "</strong></td></tr>";
        }
    }
    htmlOut << "</tbody></table><table><thead><tr><th>Route ID</th><th>From &rarr; To</th><th>Travel Time</th><th>Capacity Used</th><th>Remaining</th></tr></thead><tbody>";
    for (const auto& rt : plan.proposedRoutes) {
        htmlOut << "<tr><td>" << escapeHtml(rt.routeId) << "</td><td>" << escapeHtml(rt.fromWarehouse) << " &rarr; " << escapeHtml(rt.toWarehouse)
                << "</td><td>" << rt.travelTime << " mins</td><td>" << rt.usedCapacity << " / " << rt.maxCapacity
                << "</td><td>" << rt.remainingCapacity() << "</td></tr>";
    }
    htmlOut << "</tbody></table></div>";

    htmlOut << "<div class='section'><h2>4. Displacement Chain & Decision Audit Trail</h2>";
    for (size_t i = 0; i < plan.displacementChain.size(); ++i)
        htmlOut << "<div class='chain-item'><strong>Step " << (i + 1) << ":</strong> " << escapeHtml(plan.displacementChain[i].reason) << "</div>";
    htmlOut << "<div class='log-list'>";
    for (const auto& line : plan.decisionLogs) htmlOut << "<div>&gt; " << escapeHtml(line) << "</div>";
    htmlOut << "</div></div>";

    htmlOut << "<div class='section'><h2>5. Supervisor Bottleneck Advisor</h2>";
    if (recommendations.empty()) htmlOut << "<p>No bottlenecks detected.</p>";
    else for (const auto& rec : recommendations)
        htmlOut << "<div class='advisor-item'><strong>Order " << escapeHtml(rec.orderId) << " [" << escapeHtml(rec.bottleneckType) << "]:</strong> " << escapeHtml(rec.impactExplanation) << "</div>";
    htmlOut << "</div></div></body></html>";
    htmlOut.close();
    return true;
}
