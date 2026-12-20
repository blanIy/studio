#include "EngineerRules.h"

#include <algorithm>
#include <cmath>
#include <limits>

DayStats dayStats(const std::vector<TimeSpan>& day) {
    DayStats s;
    for (const TimeSpan& t : day) {
        if (s.sessions == 0) {
            s.first = t.start;
            s.last = t.end;
        }
        else {
            s.first = std::min(s.first, t.start);
            s.last = std::max(s.last, t.end);
        }
        ++s.sessions;
        s.minutes += t.end - t.start;
    }
    return s;
}

EngineerBlock checkEngineerDay(const std::vector<TimeSpan>& day, long long start, long long end) {
    bool tooClose = false;
    for (const TimeSpan& t : day) {
        if (t.start < end && start < t.end) return EngineerBlock::BUSY;
        const long long gap = (t.end <= start) ? start - t.end : t.start - end;
        if (gap < Studio::kMinBreakMinutes) tooClose = true;
    }
    if (tooClose) return EngineerBlock::BREAK_TOO_SHORT;
    const DayStats s = dayStats(day);
    if (s.minutes + (end - start) > std::llround(Studio::kMaxEngineerHoursPerDay * 60.0))
        return EngineerBlock::DAY_HOURS_LIMIT;
    if (s.sessions + 1 > Studio::kMaxEngineerSessionsPerDay) return EngineerBlock::DAY_SESSIONS_LIMIT;
    return EngineerBlock::NONE;
}

long long presenceIncrease(const std::vector<TimeSpan>& day, long long start, long long end) {
    const DayStats s = dayStats(day);
    if (s.sessions == 0) return std::numeric_limits<long long>::max();
    return (std::max(s.last, end) - std::min(s.first, start)) - s.presence();
}

bool isBetterCandidate(const Candidate& a, const Candidate& b) {
    if (a.increase != b.increase) return a.increase < b.increase;
    if (a.load != b.load) return a.load < b.load;
    return a.id < b.id;
}
