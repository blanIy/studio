#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <exception>
#include <sstream>
#include <vector>

#include "DateTime.h"
#include "Track.h"
#include "Utils.h"

namespace {
class GroupedNumbers : public std::numpunct<char> {
protected:
    char do_decimal_point() const override { return ','; }
    char do_thousands_sep() const override { return ' '; }
    std::string do_grouping() const override { return "\3"; }
};

bool checkMoney() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (double value : {0.0, -0.0, 1.005, -1.005, 1234567.89, 2.675,
                        std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
                        nan, std::copysign(nan, -1.0)}) {
        std::ostringstream old;
        old << std::fixed << std::setprecision(2) << value << " BYN";
        if (util::formatMoney(value) != old.str()) {
            std::cerr << "money: old=" << old.str() << " new=" << util::formatMoney(value) << '\n';
            return false;
        }
    }
    return true;
}

bool checkDateTime() {
    for (int year : {2000, 2026, 2099, 2100}) {
        const DateTime value(year, 12, 21, 9, 5);
        std::ostringstream old;
        old << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2) << 12 << '-' << std::setw(2) << 21;
        if (value.dateString() != old.str()) { std::cerr << "date mismatch\n"; return false; }
        old << ' ' << std::setw(2) << 9 << ':' << std::setw(2) << 5;
        if (value.toString() != old.str()) { std::cerr << "datetime mismatch\n"; return false; }
    }
    return true;
}

bool checkDuration() {
    for (int seconds : {0, 1, 59, 60, 187, 3600, 14400}) {
        const Track track(1, TrackOwnership{1, 1}, "Test", TrackVersion::DEMO, "1/test.wav",
                          TrackTiming{seconds, DateTime(2026, 12, 21)}, "");
        std::ostringstream old;
        old << seconds / 60 << ':' << std::setfill('0') << std::setw(2) << seconds % 60;
        if (track.formatDuration() != old.str()) { std::cerr << "duration mismatch\n"; return false; }
    }
    return true;
}
}

int runFormattingChecks() {
    const std::locale saved;
    const std::vector<std::locale> locales{std::locale::classic(), std::locale(std::locale::classic(), new GroupedNumbers)};
    for (const auto& locale : locales) {
        std::locale::global(locale);
        const bool ok = checkMoney() && checkDateTime() && checkDuration();
        std::locale::global(saved);
        if (!ok) {
            std::cerr << "Formatting differs from the original stream representation\n";
            return 1;
        }
    }
    return 0;
}

int main() {
    try {
        return runFormattingChecks();
    } catch (const std::exception& error) {
        std::cerr << "Formatting test exception: " << error.what() << '\n';
        return 1;
    }
}
