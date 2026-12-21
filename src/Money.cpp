#include "Money.h"
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>

bool Money::parseMinorUnits(const std::string& text, int64_t& outMinor) {
    if (text.empty()) return false;
    size_t dotPos = text.find('.');
    std::string majorStr = (dotPos == std::string::npos) ? text : text.substr(0, dotPos);
    std::string minorStr = (dotPos == std::string::npos) ? "00" : text.substr(dotPos + 1);

    if (dotPos != std::string::npos && minorStr.find('.') != std::string::npos) return false;
    if (minorStr.length() > 2 || majorStr.empty()) return false;

    for (char c : majorStr) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    for (char c : minorStr) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    if (minorStr.length() == 1) minorStr += '0';

    try {
        int64_t majorVal = std::stoll(majorStr);
        int64_t minorVal = std::stoll(minorStr);
        int64_t multiplied = 0;
        if (!safeMultiply(majorVal, 100, multiplied)) return false;
        if (!safeAdd(multiplied, minorVal, outMinor)) return false;
        return true;
    } catch (...) {
        return false;
    }
}

std::string Money::formatMinorUnits(int64_t minorUnits) {
    bool negative = minorUnits < 0;
    uint64_t absVal = negative
        ? static_cast<uint64_t>(-(minorUnits + 1)) + 1ULL
        : static_cast<uint64_t>(minorUnits);
    uint64_t major = absVal / 100;
    uint64_t minor = absVal % 100;

    std::ostringstream oss;
    if (negative) oss << "-";
    oss << major << "." << std::setw(2) << std::setfill('0') << minor;
    return oss.str();
}

bool Money::safeAdd(int64_t a, int64_t b, int64_t& result) {
    const int64_t maxVal = std::numeric_limits<int64_t>::max();
    const int64_t minVal = std::numeric_limits<int64_t>::min();
    if (b > 0 && a > maxVal - b) return false;
    if (b < 0 && a < minVal - b) return false;
    result = a + b;
    return true;
}

bool Money::safeMultiply(int64_t priceMinor, int64_t qty, int64_t& result) {
    if (priceMinor == 0 || qty == 0) {
        result = 0;
        return true;
    }
    const int64_t maxVal = std::numeric_limits<int64_t>::max();
    if (priceMinor < 0 || qty < 0) return false;
    if (priceMinor > maxVal / qty) return false;
    result = priceMinor * qty;
    return true;
}
