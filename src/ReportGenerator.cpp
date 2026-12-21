#include "ReportGenerator.h"
#include "Money.h"
#include <fstream>
#include <string>

namespace {
std::string tag(const std::string& name, const std::string& content, const std::string& attrs = "") {
    if (attrs.empty()) return "<" + name + ">" + content + "</" + name + ">";
    return "<" + name + " " + attrs + ">" + content + "</" + name + ">";
}
}

std::string ReportGenerator::escapeHtml(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out += c;        break;
        }
    }
    return out;
}

bool ReportGenerator::generateDashboardReport(const std::string& htmlPath,
                                              const std::string& cssPath,
                                              const InventoryManager& inventory,
                                              const TransactionManager& txManager,
                                              std::string& error) {
    if (htmlPath.empty() || cssPath.empty()) {
        error = "Report output paths cannot be empty.";
        return false;
    }

    std::ofstream cssOut(cssPath, std::ios::out | std::ios::trunc);
    if (!cssOut.is_open()) {
        error = "Unable to open CSS output file: " + cssPath;
        return false;
    }

    cssOut << ":root {\n"
           << "  --bg: #f1f5f9;\n"
           << "  --surface: #ffffff;\n"
           << "  --primary: #0f172a;\n"
           << "  --accent: #2563eb;\n"
           << "  --accent-hover: #1d4ed8;\n"
           << "  --text: #1e293b;\n"
           << "  --muted: #64748b;\n"
           << "  --border: #e2e8f0;\n"
           << "  --in-bg: #dcfce7;\n"
           << "  --in-fg: #15803d;\n"
           << "  --low-bg: #fef3c7;\n"
           << "  --low-fg: #b45309;\n"
           << "  --out-bg: #fee2e2;\n"
           << "  --out-fg: #b91c1c;\n"
           << "}\n"
           << "* { box-sizing: border-box; margin: 0; padding: 0; }\n"
           << "body { font-family: Arial, sans-serif; background: var(--bg); color: var(--text); line-height: 1.5; }\n"
           << "header { background: var(--primary); color: #ffffff; padding: 20px 28px; display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 12px; }\n"
           << "header h1 { font-size: 22px; }\n"
           << "header p { font-size: 13px; color: #cbd5e1; }\n"
           << "nav { background: var(--surface); border-bottom: 1px solid var(--border); padding: 12px 28px; display: flex; flex-wrap: wrap; gap: 14px; }\n"
           << "nav a { text-decoration: none; color: var(--accent); font-weight: 600; font-size: 14px; padding: 6px 12px; border-radius: 6px; }\n"
           << "nav a:hover, nav a:focus { background: #eff6ff; color: var(--accent-hover); outline: 2px solid var(--accent); }\n"
           << "main { max-width: 1280px; margin: 24px auto; padding: 0 20px; display: flex; flex-direction: column; gap: 24px; }\n"
           << ".cards { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 16px; }\n"
           << ".card { background: var(--surface); border: 1px solid var(--border); border-radius: 10px; padding: 18px; }\n"
           << ".card span { font-size: 12px; color: var(--muted); font-weight: 600; text-transform: uppercase; }\n"
           << ".card h2 { font-size: 22px; margin-top: 6px; color: var(--primary); }\n"
           << ".panel { background: var(--surface); border: 1px solid var(--border); border-radius: 10px; padding: 20px; }\n"
           << ".panel h2 { font-size: 18px; margin-bottom: 14px; color: var(--primary); }\n"
           << ".table-wrap { width: 100%; overflow-x: auto; }\n"
           << "table { width: 100%; border-collapse: collapse; font-size: 14px; text-align: left; }\n"
           << "th { background: #f8fafc; color: #475569; padding: 10px 12px; border-bottom: 1px solid var(--border); font-size: 12px; text-transform: uppercase; }\n"
           << "td { padding: 10px 12px; border-bottom: 1px solid #f1f5f9; }\n"
           << "tr:hover td { background: #f8fafc; }\n"
           << ".badge { display: inline-block; padding: 3px 10px; border-radius: 999px; font-size: 12px; font-weight: 700; }\n"
           << ".in { background: var(--in-bg); color: var(--in-fg); }\n"
           << ".low { background: var(--low-bg); color: var(--low-fg); }\n"
           << ".out { background: var(--out-bg); color: var(--out-fg); }\n"
           << ".two-col { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }\n"
           << "footer { text-align: center; padding: 18px; color: var(--muted); font-size: 13px; }\n"
           << "@media (max-width: 900px) { .two-col { grid-template-columns: 1fr; } }\n"
           << "@media (max-width: 600px) { header, nav { padding: 14px 16px; } main { padding: 0 12px; } }\n";

    cssOut.flush();
    if (cssOut.fail()) {
        cssOut.close();
        error = "Failed writing CSS file.";
        return false;
    }
    cssOut.close();

    std::ofstream out(htmlPath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        error = "Unable to open HTML report file: " + htmlPath;
        return false;
    }

    InventoryMetrics m = inventory.calculateMetrics();
    auto products = inventory.getAllProducts();
    auto restockList = DecisionEngine::getRestockingPriorities(inventory);
    auto recentTxs = txManager.getRecentTransactions(15);
    std::string generatedDate = Transaction::currentTimestamp();

    out << "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n"
        << "  <meta charset=\"UTF-8\">\n"
        << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        << "  " << tag("title", "NovaTech Supplies - Inventory Dashboard") << "\n"
        << "  <link rel=\"stylesheet\" href=\"dashboard.css\">\n"
        << "</head>\n<body>\n";

    out << "  <header>\n"
        << "    " << tag("div", tag("h1", "NovaTech Supplies") + tag("p", "Dual-Warehouse Inventory &amp; Transaction Management Dashboard")) << "\n"
        << "    " << tag("div", "Report Generated: " + escapeHtml(generatedDate)) << "\n"
        << "  </header>\n";

    out << "  <nav aria-label=\"Dashboard Sections\">\n"
        << "    " << tag("a", "Summary", "href=\"#summary\"") << "\n"
        << "    " << tag("a", "Warehouses &amp; Valuation", "href=\"#warehouses\"") << "\n"
        << "    " << tag("a", "Product Inventory", "href=\"#inventory\"") << "\n"
        << "    " << tag("a", "Restocking Recommendations", "href=\"#restocking\"") << "\n"
        << "    " << tag("a", "Recent Transactions", "href=\"#transactions\"") << "\n"
        << "  </nav>\n";

    out << "  <main>\n"
        << "    <section id=\"summary\" class=\"cards\">\n"
        << "      " << tag("div", tag("span", "Total Products") + tag("h2", std::to_string(m.totalProducts)), "class=\"card\"") << "\n"
        << "      " << tag("div", tag("span", "Total Available Units") + tag("h2", std::to_string(m.totalAvailableUnits)), "class=\"card\"") << "\n"
        << "      " << tag("div", tag("span", "In Stock") + tag("h2", std::to_string(m.inStockCount)), "class=\"card\"") << "\n"
        << "      " << tag("div", tag("span", "Low Stock") + tag("h2", std::to_string(m.lowStockCount)), "class=\"card\"") << "\n"
        << "      " << tag("div", tag("span", "Out of Stock") + tag("h2", std::to_string(m.outOfStockCount)), "class=\"card\"") << "\n"
        << "      " << tag("div", tag("span", "Total Valuation") + tag("h2", "Rs. " + Money::formatMinorUnits(m.totalValueMinor)), "class=\"card\"") << "\n"
        << "    </section>\n";

    out << "    <section id=\"warehouses\" class=\"two-col\">\n"
        << "      <div class=\"panel\">" << tag("h2", "Warehouse Valuation Breakdown") << "<div class=\"table-wrap\"><table>\n"
        << "        <thead>" << tag("tr", tag("th", "Warehouse") + tag("th", "Inventory Value")) << "</thead>\n"
        << "        <tbody>\n"
        << "          " << tag("tr", tag("td", "Warehouse A") + tag("td", "Rs. " + Money::formatMinorUnits(m.warehouseAValueMinor))) << "\n"
        << "          " << tag("tr", tag("td", "Warehouse B") + tag("td", "Rs. " + Money::formatMinorUnits(m.warehouseBValueMinor))) << "\n"
        << "          " << tag("tr", tag("td", tag("strong", "Combined Total")) + tag("td", tag("strong", "Rs. " + Money::formatMinorUnits(m.totalValueMinor)))) << "\n"
        << "        </tbody>\n"
        << "      </table></div></div>\n"
        << "      <div class=\"panel\">" << tag("h2", "Holding Extremes") << "<div class=\"table-wrap\"><table>\n"
        << "        <thead>" << tag("tr", tag("th", "Metric") + tag("th", "Product") + tag("th", "Holding Value")) << "</thead>\n"
        << "        <tbody>\n";

    if (m.hasHoldings) {
        out << "          " << tag("tr", tag("td", "Highest-Value Holding") + tag("td", escapeHtml(m.highestHoldingId + " - " + m.highestHoldingName)) + tag("td", "Rs. " + Money::formatMinorUnits(m.highestHoldingValueMinor))) << "\n"
            << "          " << tag("tr", tag("td", "Lowest-Value Holding") + tag("td", escapeHtml(m.lowestHoldingId + " - " + m.lowestHoldingName)) + tag("td", "Rs. " + Money::formatMinorUnits(m.lowestHoldingValueMinor))) << "\n";
    } else {
        out << "          " << tag("tr", tag("td", "No product holdings available.", "colspan=\"3\"")) << "\n";
    }

    out << "        </tbody>\n      </table></div></div>\n    </section>\n";
out << "    <section id=\"inventory\" class=\"panel\">" << tag("h2", "Product Inventory") << "<div class=\"table-wrap\">\n"
<< "      " << tag("tr",
tag("th", "ID") + tag("th", "Product Name") + tag("th", "Category") + tag("th", "Unit Price") +
tag("th", "Warehouse A") + tag("th", "Warehouse B") + tag("th", "Combined") +
tag("th", "Min Threshold") + tag("th", "Status")) << "\n"
<< "      \n";
for (const auto& p : products) {
std::string cls = "in";
if (p.getStockStatus() == StockStatus::LowStock) cls = "low";
else if (p.getStockStatus() == StockStatus::OutOfStock) cls = "out";
std::string badge = tag("span", escapeHtml(p.getStockStatusString()), "class=\"badge " + cls + "\"");
out << "        " << tag("tr",
tag("td", escapeHtml(p.getId())) +
tag("td", escapeHtml(p.getName())) +
tag("td", escapeHtml(p.getCategory())) +
tag("td", "Rs. " + Money::formatMinorUnits(p.getUnitPriceMinor())) +
tag("td", std::to_string(p.getWarehouseAQty())) +
tag("td", std::to_string(p.getWarehouseBQty())) +
tag("td", std::to_string(p.getTotalQty())) +
tag("td", std::to_string(p.getMinThreshold())) +
tag("td", badge)) << "\n";
}
out << "      \n    \n";
out << "    <section id=\"restocking\" class=\"panel\">" << tag("h2", "Prioritised Restocking Recommendations") << "<div class=\"table-wrap\">\n"
<< "      " << tag("tr",
tag("th", "Priority") + tag("th", "Product") + tag("th", "Current") +
tag("th", "Min") + tag("th", "Shortage") + tag("th", "Est. Cost") + tag("th", "Reason")) << "\n"
<< "      \n";
int rank = 1;
for (const auto& r : restockList) {
out << "        " << tag("tr",
tag("td", "#" + std::to_string(rank++)) +
tag("td", escapeHtml(r.productId + " - " + r.productName)) +
tag("td", std::to_string(r.currentTotal)) +
tag("td", std::to_string(r.minThreshold)) +
tag("td", std::to_string(r.shortageUnits)) +
tag("td", "Rs. " + Money::formatMinorUnits(r.replenishmentCostMinor)) +
tag("td", escapeHtml(r.reason))) << "\n";
}
if (restockList.empty()) {
out << "        " << tag("tr", tag("td", "All products meet minimum stock thresholds.", "colspan=\"7\"")) << "\n";
}
out << "      \n    \n";
out << "    <section id=\"transactions\" class=\"panel\">" << tag("h2", "Recent Transaction History") << "<div class=\"table-wrap\">\n"
<< "      " << tag("tr",
tag("th", "Reference") + tag("th", "Product") + tag("th", "Type") +
tag("th", "Qty") + tag("th", "From") + tag("th", "To") +
tag("th", "Prev (A/B)") + tag("th", "Updated (A/B)") + tag("th", "Timestamp")) << "\n"
<< "      \n";
for (const auto& tx : recentTxs) {
out << "        " << tag("tr",
tag("td", escapeHtml(tx.getReference())) +
tag("td", escapeHtml(tx.getProductId())) +
tag("td", escapeHtml(tx.getTypeString())) +
tag("td", std::to_string(tx.getQuantity())) +
tag("td", escapeHtml(Product::warehouseToString(tx.getSourceWarehouse()))) +
tag("td", escapeHtml(Product::warehouseToString(tx.getDestWarehouse()))) +
tag("td", std::to_string(tx.getPrevQtyA()) + " / " + std::to_string(tx.getPrevQtyB())) +
tag("td", std::to_string(tx.getUpdatedQtyA()) + " / " + std::to_string(tx.getUpdatedQtyB())) +
tag("td", escapeHtml(tx.getTimestamp()))) << "\n";
}
if (recentTxs.empty()) {
out << "        " << tag("tr", tag("td", "No transactions recorded yet.", "colspan=\"9\"")) << "\n";
}
out << "      \n    \n"
<< "  \n"
<< "  " << tag("footer", "NovaTech Supplies Inventory Management System - Generated directly from C++17 Application") << "\n"
<< "\n\n";
out.flush();
if (out.fail()) {
out.close();
error = "Failed writing HTML report.";
return false;
}
out.close();
return true;
}