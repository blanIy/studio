#include "ReportService.h"

#include <algorithm>
#include <map>
#include <set>

#include "EngineerRules.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Pricing.h"
#include "Utils.h"

namespace {

PayrollLine sessionPayrollLine(const Studio& studio, const SoundEngineer& eng, const Session& s) {
    PayrollLine line;
    line.sessionId = s.getId();
    line.date = s.end();
    line.title = s.typeName() + " " + s.start().toString();
    const OrderItem* item = studio.orderOps().orderItemOfSession(s.getId());
    if (const bool perTrack = item != nullptr &&
                          studio.catalog().services().get(item->data().serviceId)->model() == ServiceModel::PER_TRACK;
        perTrack) {
        line.kind = PayrollLine::Kind::PER_TRACK;
        line.itemId = item->getId();
        line.title = "«" + item->data().serviceName + "» (в студии)";
        line.base = roundMoney(item->netPrice());
        line.percent = eng.getPerTrackPercent();
        line.amount = roundMoney(line.base * line.percent / 100.0);
    }
    else {
        line.kind = PayrollLine::Kind::HOURLY;
        line.hours = s.durationHours();
        line.base = eng.getPayRatePerHour();
        line.amount = roundMoney(line.hours * line.base);
    }
    return line;
}

PayrollLine itemPayrollLine(const SoundEngineer& eng, const OrderItem& item) {
    const OrderItemData& d = item.data();
    PayrollLine line;
    line.kind = PayrollLine::Kind::PER_TRACK;
    line.date = d.completedAt;
    line.itemId = item.getId();
    line.title = "«" + d.serviceName + "»" + (d.tariffName.empty() ? "" : " / " + d.tariffName);
    line.base = roundMoney(item.netPrice());
    line.percent = eng.getPerTrackPercent();
    line.amount = roundMoney(line.base * line.percent / 100.0);
    return line;
}

}  // namespace

ReportService::ReportService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

ReportService::Range ReportService::range(const DateTime& from, const DateTime& to) {
    Range r;
    r.from = from.dayStart().toMinutes();
    r.to = to.dayStart().toMinutes() + 24 * 60;
    if (r.to <= r.from) throw ValidationException("конец периода не может быть раньше начала");
    if ((r.to - r.from) / (24 * 60) > kMaxPeriodDays) throw ValidationException("период не должен превышать 366 дней");
    return r;
}

// ---------- Выручка ----------

RevenueReport ReportService::revenue(const DateTime& from, const DateTime& to) const {
    auth_.require(Permission::ViewReports);
    const Range r = range(from, to);
    RevenueReport rep;
    rep.from = from.dayStart();
    rep.to = to.dayStart();
    std::map<std::string, RevenueLine, std::less<>> byService;
    const auto days = static_cast<int>((r.to - r.from) / (24 * 60));
    for (int i = 0; i < days; ++i) {
        DayRevenue d;
        d.day = DateTime::fromMinutes(r.from + static_cast<long long>(i) * 24 * 60);
        rep.byDay.push_back(d);
    }
    for (const auto& order : studio_.queries().orders()) {
        if (order.getStatus() != OrderStatus::PAID) continue;
        const long long created = order.getCreatedAt().toMinutes();
        if (created < r.from || created >= r.to) continue;
        ++rep.orders;
        DayRevenue& day = rep.byDay[static_cast<std::size_t>((created - r.from) / (24 * 60))];
        ++day.orders;
        for (const OrderItem* item : studio_.orderOps().itemsOfOrder(order.getId())) {
            const OrderItemData& d = item->data();
            ++rep.items;
            rep.gross += d.price;
            rep.refunds += d.refundedAmount;
            day.net += d.price - d.refundedAmount;
            RevenueLine& line = byService[d.serviceName];
            line.name = d.serviceName;
            ++line.items;
            line.gross += d.price;
            line.refunds += d.refundedAmount;
        }
    }
    rep.gross = roundMoney(rep.gross);
    rep.refunds = roundMoney(rep.refunds);
    rep.net = roundMoney(rep.gross - rep.refunds);
    rep.averageCheck = rep.orders == 0 ? 0.0 : roundMoney(rep.net / rep.orders);
    for (auto& [name, line] : byService) {
        line.gross = roundMoney(line.gross);
        line.refunds = roundMoney(line.refunds);
        rep.byService.push_back(line);
    }
    std::ranges::sort(rep.byService, [](const RevenueLine& a, const RevenueLine& b) {
        if (a.net() != b.net()) return a.net() > b.net();
        return a.name < b.name;
    });
    for (DayRevenue& d : rep.byDay) d.net = roundMoney(d.net);
    return rep;
}

// ---------- Оплата труда ----------

PayrollReport ReportService::buildPayroll(const SoundEngineer& eng, const DateTime& from, const DateTime& to,
                                          const DateTime& asOf) const {
    const Range r = range(from, to);
    PayrollReport rep;
    rep.engineerId = eng.getId();
    rep.name = eng.getName();
    rep.from = from.dayStart();
    rep.to = to.dayStart();
    const long long until = asOf.toMinutes();

    for (const auto& sp : studio_.queries().sessions()) {
        const Session& s = *sp;
        if (s.status() != SessionStatus::CONFIRMED || s.engineerId() != eng.getId()) continue;
        if (const long long end = s.end().toMinutes(); end < r.from || end >= r.to || end > until) continue;  // считаем только проведённые сессии
        PayrollLine line = sessionPayrollLine(studio_, eng, s);
        rep.lines.push_back(line);
    }
    for (const auto& item : studio_.queries().orderItems()) {
        const OrderItemData& d = item.data();
        if (d.hasSlot || d.engineerId != eng.getId() || d.status != OrderItemStatus::DONE) continue;
        if (const long long done = d.completedAt.toMinutes(); done < r.from || done >= r.to) continue;
        PayrollLine line = itemPayrollLine(eng, item);
        rep.lines.push_back(line);
    }
    std::ranges::sort(rep.lines, [](const PayrollLine& a, const PayrollLine& b) {
        if (a.date != b.date) return a.date < b.date;
        return a.sessionId != b.sessionId ? a.sessionId < b.sessionId : a.itemId < b.itemId;
    });
    for (const PayrollLine& l : rep.lines) {
        if (l.kind == PayrollLine::Kind::HOURLY) {
            rep.hours += l.hours;
            rep.hourlyTotal += l.amount;
        }
        else {
            rep.perTrackTotal += l.amount;
        }
    }
    rep.hourlyTotal = roundMoney(rep.hourlyTotal);
    rep.perTrackTotal = roundMoney(rep.perTrackTotal);
    rep.total = roundMoney(rep.hourlyTotal + rep.perTrackTotal);
    return rep;
}

PayrollSheet ReportService::payrollSheet(const DateTime& from, const DateTime& to, const DateTime& asOf) const {
    auth_.require(Permission::ViewPayroll);
    PayrollSheet sheet;
    sheet.from = from.dayStart();
    sheet.to = to.dayStart();
    for (const auto& e : studio_.queries().engineers()) {
        sheet.reports.push_back(buildPayroll(e, from, to, asOf));
        sheet.total += sheet.reports.back().total;
    }
    sheet.total = roundMoney(sheet.total);
    return sheet;
}

PayrollReport ReportService::payroll(int engineerId, const DateTime& from, const DateTime& to, const DateTime& asOf) const {
    const User* u = auth_.currentUser();
    if (u == nullptr) throw PermissionDeniedException("требуется авторизация");
    if (!can(u->getRole(), Permission::ViewPayroll)) {
        auth_.require(Permission::ViewOwnPayroll);
        if (u->getRole() != Role::ENGINEER || u->getLinkedPersonId() != engineerId)
            throw PermissionDeniedException("чужая ведомость");
    }
    return buildPayroll(studio_.queries().engineers().get(engineerId), from, to, asOf);
}

PayrollReport ReportService::myPayroll(const DateTime& from, const DateTime& to, const DateTime& asOf) const {
    auth_.require(Permission::ViewOwnPayroll);
    const User* u = auth_.currentUser();
    if (u->getRole() != Role::ENGINEER) throw PermissionDeniedException("начисления есть только у звукорежиссёров");
    return buildPayroll(studio_.queries().engineers().get(u->getLinkedPersonId()), from, to, asOf);
}

StudioResult ReportService::studioResult(const DateTime& from, const DateTime& to, const DateTime& asOf) const {
    auth_.require(Permission::ViewReports);
    auth_.require(Permission::ViewPayroll);
    StudioResult res;
    res.from = from.dayStart();
    res.to = to.dayStart();
    res.revenue = revenue(from, to).net;
    res.payroll = payrollSheet(from, to, asOf).total;
    res.result = roundMoney(res.revenue - res.payroll);
    return res;
}

// ---------- Эффективность подбора ----------

namespace {

using DayKey = std::pair<int, long long>;  // звукорежиссёр, начало дня

EfficiencyMetrics measure(const std::map<DayKey, std::vector<TimeSpan>>& days, int sessions, int unassigned) {
    EfficiencyMetrics m;
    m.sessions = sessions;
    m.unassigned = unassigned;
    std::set<int> engineers;
    for (const auto& [key, spans] : days) {
        const DayStats s = dayStats(spans);
        ++m.engineerDays;
        m.presenceMinutes += s.presence();
        m.loadMinutes += s.minutes;
        engineers.insert(key.first);
    }
    m.idleMinutes = m.presenceMinutes - m.loadMinutes;
    m.engineersUsed = static_cast<int>(engineers.size());
    return m;
}

std::optional<Candidate> bestCandidate(const Studio& studio, const Session& session,
                                       std::map<DayKey, std::vector<TimeSpan>>& state, bool smart) {
    const long long a = session.start().toMinutes();
    const long long b = session.end().toMinutes();
    const long long day = session.start().dayStart().toMinutes();
    const auto skill = requiredSkill(session.type());
    std::optional<Candidate> best;
    for (const auto& e : studio.queries().engineers()) {
        if (skill && !e.hasSkill(*skill)) continue;
        const std::vector<TimeSpan>& spans = state[{e.getId(), day}];
        if (checkEngineerDay(spans, a, b) != EngineerBlock::NONE) continue;
        const Candidate c{e.getId(), presenceIncrease(spans, a, b), dayStats(spans).minutes};
        if (!best || (smart ? isBetterCandidate(c, *best) : c.id < best->id)) best = c;
    }
    return best;
}

double percentOf(long long part, long long whole) {
    return whole <= 0 ? 0.0 : roundMoney(100.0 * static_cast<double>(part) / static_cast<double>(whole));
}

}  // namespace

EfficiencyReport ReportService::efficiency(const DateTime& from, const DateTime& to) const {
    auth_.require(Permission::ViewReports);
    const Range r = range(from, to);
    EfficiencyReport rep;
    rep.from = from.dayStart();
    rep.to = to.dayStart();

    std::vector<const Session*> sessions;
    for (const auto& s : studio_.queries().sessions()) {
        if (s->status() != SessionStatus::CONFIRMED || s->type() == SessionType::RENTAL || s->engineerId() == 0) continue;
        const long long start = s->start().toMinutes();
        if (start >= r.from && start < r.to) sessions.push_back(s.get());
    }
    std::ranges::sort(sessions, [](const Session* a, const Session* b) { return a->getId() < b->getId(); });
    rep.sessionsConsidered = static_cast<int>(sessions.size());

    std::map<DayKey, std::vector<TimeSpan>> actual;
    for (const Session* s : sessions)
        actual[{s->engineerId(), s->start().dayStart().toMinutes()}].push_back({s->start().toMinutes(), s->end().toMinutes()});
    rep.actual = measure(actual, rep.sessionsConsidered, 0);
    for (const auto& [key, spans] : actual) {
        const DayStats stats = dayStats(spans);
        rep.actualDays.emplace_back(key.first, DateTime::fromMinutes(key.second),
            static_cast<int>(spans.size()), stats.presence(), stats.minutes);
    }

    for (const bool smart : {true, false}) {
        std::map<DayKey, std::vector<TimeSpan>> state;
        int assigned = 0;
        int unassigned = 0;
        for (const Session* s : sessions) {
            const long long a = s->start().toMinutes();
            const long long b = s->end().toMinutes();
            const long long day = s->start().dayStart().toMinutes();
            const auto best = bestCandidate(studio_, *s, state, smart);
            if (!best) {
                ++unassigned;
                continue;
            }
            state[{best->id, day}].push_back({a, b});
            ++assigned;
        }
        // Пустые записи, созданные оператором [], в расчёт не входят
        for (auto it = state.begin(); it != state.end();) it = it->second.empty() ? state.erase(it) : std::next(it);
        (smart ? rep.smart : rep.naive) = measure(state, assigned, unassigned);
    }
    rep.engineerDaysSaved = rep.naive.engineerDays - rep.smart.engineerDays;
    rep.presenceSavedMinutes = rep.naive.presenceMinutes - rep.smart.presenceMinutes;
    rep.idleSavedMinutes = rep.naive.idleMinutes - rep.smart.idleMinutes;
    rep.presenceSavedPercent = percentOf(rep.presenceSavedMinutes, rep.naive.presenceMinutes);
    rep.idleSavedPercent = percentOf(rep.idleSavedMinutes, rep.naive.idleMinutes);
    return rep;
}

// ---------- Журнал поломок ----------

std::vector<const AuditEntry*> ReportService::failureLog(const DateTime& from, const DateTime& to) const {
    auth_.require(Permission::ViewReports);
    const Range r = range(from, to);
    std::vector<const AuditEntry*> out;
    for (const auto& e : studio_.activity().auditLog()) {
        if (e.getCategory() != AuditCategory::FAILURE) continue;
        const long long t = e.getTime().toMinutes();
        if (t >= r.from && t < r.to) out.push_back(&e);
    }
    std::ranges::sort(out, [](const AuditEntry* a, const AuditEntry* b) {
        if (a->getTime() != b->getTime()) return a->getTime() > b->getTime();
        return a->getId() > b->getId();
    });
    return out;
}
