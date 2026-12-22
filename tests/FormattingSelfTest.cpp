#include <cmath>
#include "OperationBoundary.h"
#include <iostream>
#include <limits>
#include <locale>
#include <exception>
#include <vector>

#include "FormattingGolden.h"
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

bool checkMoney(std::size_t localeIndex) {
    for (const auto& test : formatting_golden::money) {
        std::string_view expected = test.expected[localeIndex];
#ifndef _MSC_VER
        // The negative NaN spelling is implementation-defined outside MSVC.
        if (std::isnan(test.value) && std::signbit(test.value)) expected = "-nan BYN";
#endif
        const auto actual = util::formatMoney(test.value);
        if (actual != expected) {
            std::cerr << "money: expected=" << expected << " actual=" << actual << '\n';
            return false;
        }
    }
    return true;
}

bool checkDateTime(std::size_t localeIndex) {
    for (const auto& test : formatting_golden::dates) {
        const DateTime value(test.year, 12, 21, 9, 5);
        if (value.dateString() != test.date[localeIndex]) { std::cerr << "date mismatch\n"; return false; }
        if (value.toString() != test.dateTime[localeIndex]) { std::cerr << "datetime mismatch\n"; return false; }
    }
    return true;
}

bool checkDuration(std::size_t localeIndex) {
    for (const auto& test : formatting_golden::durations) {
        const Track track(1, TrackOwnership{1, 1}, "Test", TrackVersion::DEMO, "1/test.wav",
                          TrackTiming{test.seconds, DateTime(2026, 12, 21)}, "");
        if (track.formatDuration() != test.expected[localeIndex]) { std::cerr << "duration mismatch\n"; return false; }
    }
    return true;
}
}

int runFormattingChecks() {
    const std::locale saved;
    const std::vector<std::locale> locales{std::locale::classic(), std::locale(std::locale::classic(), new GroupedNumbers)};
    for (std::size_t localeIndex = 0; localeIndex < locales.size(); ++localeIndex) {
        std::locale::global(locales[localeIndex]);
        const bool ok = checkMoney(localeIndex) && checkDateTime(localeIndex) && checkDuration(localeIndex);
        std::locale::global(saved);
        if (!ok) {
            std::cerr << "Formatting differs from the original stream representation\n";
            return 1;
        }
    }
    return 0;
}

int main() {
    int result = 1;
    operation::run([&result]() { result = runFormattingChecks(); }, [](const std::exception& error) {
        std::cerr << "Formatting test exception: " << error.what() << '\n';
    });
    return result;
}
