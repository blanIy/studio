#pragma once
#include <string>
#include <vector>

#include "AuthService.h"
#include "Audit.h"
#include "Studio.h"

// Периоды задаются датами: учитываются целые дни с from по to включительно (не больше 366 дней).

struct RevenueLine {
    std::string name;
    int items = 0;
    double gross = 0.0;
    double refunds = 0.0;
    double net() const { return gross - refunds; }
};

struct DayRevenue {
    DateTime day;
    int orders = 0;
    double net = 0.0;
};

// Выручка по оплаченным заказам. Возвраты относятся к дате исходного заказа.
struct RevenueReport {
    DateTime from;
    DateTime to;
    int orders = 0;
    int items = 0;
    double gross = 0.0;
    double refunds = 0.0;
    double net = 0.0;
    double averageCheck = 0.0;           // net / orders
    std::vector<RevenueLine> byService;  // по убыванию выручки
    std::vector<DayRevenue> byDay;       // каждый день периода, для графика
};

struct PayrollLine {
    enum class Kind { HOURLY, PER_TRACK };
    Kind kind = Kind::HOURLY;
    DateTime date;
    int sessionId = 0;
    int itemId = 0;
    std::string title;
    double hours = 0.0;    // для HOURLY
    double base = 0.0;     // ставка за час или цена позиции за вычетом возвратов
    double percent = 0.0;  // для PER_TRACK
    double amount = 0.0;
};

struct PayrollReport {
    int engineerId = 0;
    std::string name;
    DateTime from;
    DateTime to;
    std::vector<PayrollLine> lines;
    double hours = 0.0;
    double hourlyTotal = 0.0;
    double perTrackTotal = 0.0;
    double total = 0.0;
};

struct PayrollSheet {
    DateTime from;
    DateTime to;
    std::vector<PayrollReport> reports;  // по всем звукорежиссёрам
    double total = 0.0;
};

struct StudioResult {
    DateTime from;
    DateTime to;
    double revenue = 0.0;  // чистая выручка
    double payroll = 0.0;
    double result = 0.0;   // выручка минус оплата труда
};

struct EfficiencyMetrics {
    int sessions = 0;           // сессий со звукорежиссёром, распределённых при этом способе
    int unassigned = 0;         // сессий, для которых способ не нашёл исполнителя
    int engineerDays = 0;       // «звукорежиссёро-дней»: сколько раз пришлось вызвать инженера в студию
    int engineersUsed = 0;      // разных звукорежиссёров за период
    long long presenceMinutes = 0;  // время нахождения в студии (от первой сессии до последней за день)
    long long loadMinutes = 0;      // время за работой
    long long idleMinutes = 0;      // окна между сессиями (присутствие минус работа)
};

// Сравнение трёх способов распределить одни и те же сессии периода по звукорежиссёрам.
// Сессии обрабатываются в порядке создания (по id), как они приходили в студию.
struct EngineerDayReport {
    int engineerId = 0;
    DateTime day;
    int sessions = 0;
    long long presenceMinutes = 0;
    long long loadMinutes = 0;
};

struct EfficiencyReport {
    DateTime from;
    DateTime to;
    int sessionsConsidered = 0;
    std::vector<EngineerDayReport> actualDays;
    EfficiencyMetrics actual;  // как назначено сейчас
    EfficiencyMetrics smart;   // умный подбор (pickEngineer)
    EfficiencyMetrics naive;   // первый свободный по номеру
    int engineerDaysSaved = 0;           // naive - smart: сколько вызовов инженера в студию сэкономлено
    long long presenceSavedMinutes = 0;  // naive - smart (может быть отрицательным: умный подбор копит работу у одного инженера)
    long long idleSavedMinutes = 0;
    double presenceSavedPercent = 0.0;   // от naive
    double idleSavedPercent = 0.0;
};

class ReportService {
public:
    static constexpr int kMaxPeriodDays = 366;

    ReportService(Studio& studio, AuthService& auth);

    // Permission::ViewReports
    RevenueReport revenue(const DateTime& from, const DateTime& to) const;
    EfficiencyReport efficiency(const DateTime& from, const DateTime& to) const;
    std::vector<const AuditEntry*> failureLog(const DateTime& from, const DateTime& to) const;  // новые первыми
    // Permission::ViewReports и Permission::ViewPayroll
    StudioResult studioResult(const DateTime& from, const DateTime& to, const DateTime& asOf) const;
    // Permission::ViewPayroll
    PayrollSheet payrollSheet(const DateTime& from, const DateTime& to, const DateTime& asOf) const;
    // Администратор: любой звукорежиссёр; звукорежиссёр (Permission::ViewOwnPayroll): только свои начисления
    PayrollReport payroll(int engineerId, const DateTime& from, const DateTime& to, const DateTime& asOf) const;
    PayrollReport myPayroll(const DateTime& from, const DateTime& to, const DateTime& asOf) const;

private:
    struct Range {
        long long from = 0;  // включительно, минуты от эпохи
        long long to = 0;    // не включительно
    };
    static Range range(const DateTime& from, const DateTime& to);
    PayrollReport buildPayroll(const SoundEngineer& eng, const DateTime& from, const DateTime& to, const DateTime& asOf) const;

    Studio& studio_;
    AuthService& auth_;
};
