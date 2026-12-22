#pragma once
#include <array>
#include <cmath>
#include <limits>
#include <string_view>

// Frozen from the original stream implementation with MSVC 19.44.
// Independent expectations: no calls to the formatters under test.
namespace formatting_golden {
struct Money { double value; std::array<std::string_view, 2> expected; };
struct Date { int year; std::array<std::string_view, 2> date; std::array<std::string_view, 2> dateTime; };
struct Duration { int seconds; std::array<std::string_view, 2> expected; };
inline const std::array<Money, 10> money{{
    {0.0, {"0.00 BYN", "0,00 BYN"}},
    {-0.0, {"-0.00 BYN", "-0,00 BYN"}},
    {1.005, {"1.00 BYN", "1,00 BYN"}},
    {-1.005, {"-1.00 BYN", "-1,00 BYN"}},
    {1234567.89, {"1234567.89 BYN", "1 234 567,89 BYN"}},
    {2.675, {"2.67 BYN", "2,67 BYN"}},
    {std::numeric_limits<double>::infinity(), {"inf BYN", "inf BYN"}},
    {-std::numeric_limits<double>::infinity(), {"-inf BYN", "-inf BYN"}},
    {std::numeric_limits<double>::quiet_NaN(), {"nan BYN", "nan BYN"}},
    {std::copysign(std::numeric_limits<double>::quiet_NaN(), -1.0), {"-nan(ind) BYN", "-nan(ind) BYN"}},
}};
inline constexpr std::array<Date, 4> dates{{
    {2000, {"2000-12-21", "2 000-12-21"}, {"2000-12-21 09:05", "2 000-12-21 09:05"}},
    {2026, {"2026-12-21", "2 026-12-21"}, {"2026-12-21 09:05", "2 026-12-21 09:05"}},
    {2099, {"2099-12-21", "2 099-12-21"}, {"2099-12-21 09:05", "2 099-12-21 09:05"}},
    {2100, {"2100-12-21", "2 100-12-21"}, {"2100-12-21 09:05", "2 100-12-21 09:05"}},
}};
inline constexpr std::array<Duration, 7> durations{{
    {0, {"0:00", "0:00"}},
    {1, {"0:01", "0:01"}},
    {59, {"0:59", "0:59"}},
    {60, {"1:00", "1:00"}},
    {187, {"3:07", "3:07"}},
    {3600, {"60:00", "60:00"}},
    {14400, {"240:00", "240:00"}},
}};
}  // namespace formatting_golden
