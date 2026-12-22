#pragma once
#include <iosfwd>
#include <string>

class DateTime {
public:
    DateTime() = default;
    DateTime(int year, int month, int day, int hour = 0, int minute = 0);

    static DateTime parse(const std::string& text);  
    static DateTime fromMinutes(long long minutesSinceEpoch);
    static DateTime now();  // системное время, с точностью до минуты

    long long toMinutes() const;
    int minuteOfDay() const { return hour_ * 60 + minute_; }
    DateTime plusMinutes(long long m) const { return fromMinutes(toMinutes() + m); }

    int year() const { return year_; }
    int month() const { return month_; }
    int day() const { return day_; }
    DateTime dayStart() const { return DateTime(year_, month_, day_, 0, 0); }

    std::string toString() const;      
    std::string dateString() const;   

    auto operator<=>(const DateTime&) const = default;

private:
    int year_ = 1970;
    int month_ = 1;
    int day_ = 1;
    int hour_ = 0;
    int minute_ = 0;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const DateTime& dt) { return dt.writeTo(os); }
};

