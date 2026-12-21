#ifndef MONEY_H
#define MONEY_H

#include <cstdint>
#include <string>

class Money {
public:
    static bool parseMinorUnits(const std::string& text, int64_t& outMinor);
    static std::string formatMinorUnits(int64_t minorUnits);
    static bool safeAdd(int64_t a, int64_t b, int64_t& result);
    static bool safeMultiply(int64_t priceMinor, int64_t qty, int64_t& result);
};

#endif
