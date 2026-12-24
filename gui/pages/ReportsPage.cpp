#include "ReportsPage.h"

#include <memory>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "BarChart.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

ReportsPage::ReportsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = ui::pageLayout(this, Format::ru("Отчёты"), Format::ru("Финансы, нагрузка и сравнение способов назначения за выбранный период"));
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    const auto range = ui::dateRangeEditors(this);
    from_ = range.from;
    to_ = range.to;
    auto* apply = ui::iconButton(Format::ru("Сформировать"), QStringLiteral("refresh"), "primary", themeManager_, this);
    bar->addWidget(ui::label(Format::ru("Период с"), nullptr, this));
    bar->addWidget(from_);
    bar->addWidget(ui::label(Format::ru("по"), nullptr, this));
    bar->addWidget(to_);
    bar->addWidget(apply);
    bar->addStretch(1);
    root->addLayout(barOwner.release());

    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildRevenueTab(), Format::ru("Выручка"));
    tabs->addTab(buildPayrollTab(), Format::ru("Оплата труда"));
    tabs->addTab(buildResultTab(), Format::ru("Результат"));
    tabs->addTab(buildEfficiencyTab(), Format::ru("Подбор звукорежиссёров"));
    tabs->addTab(buildFailuresTab(), Format::ru("Поломки"));
    root->addWidget(tabs, 1);
    connect(apply, &QPushButton::clicked, this, &ReportsPage::refresh);
}

QWidget* ReportsPage::buildRevenueTab() {
    auto* w = new QWidget(this);
    auto* l = new QVBoxLayout(w);
    revenueSummary_ = ui::label(QString(), "h2", w);
    l->addWidget(revenueSummary_);
    chart_ = new BarChart(themeManager_, w);
    l->addWidget(chart_);
    byService_ = ui::table({ Format::ru("Услуга"), Format::ru("Позиций"), Format::ru("Выручка"), Format::ru("Возвраты"), Format::ru("Чистая") }, w);
    l->addWidget(byService_, 1);
    return w;
}

QWidget* ReportsPage::buildPayrollTab() {
    auto* w = new QWidget(this);
    auto* l = new QVBoxLayout(w);
    payrollTotal_ = ui::label(QString(), "price", w);
    l->addWidget(payrollTotal_);
    payroll_ = ui::table({ Format::ru("Звукорежиссёр"), Format::ru("Часы"), Format::ru("За часы"), Format::ru("За треки"), Format::ru("Итого") }, w);
    l->addWidget(payroll_, 1);
    l->addWidget(ui::label(Format::ru("Выберите звукорежиссёра, чтобы увидеть начисления по строкам"), "caption", w));
    payrollLines_ = ui::table({ Format::ru("Дата"), Format::ru("Основание"), Format::ru("Часы"), Format::ru("Процент"), Format::ru("Начислено") }, w);
    l->addWidget(payrollLines_, 1);
    connect(payroll_, &QTableWidget::itemSelectionChanged, this, [this]() {
        const auto items = payroll_->selectedItems();
        payrollLines_->setRowCount(0);
        if (items.isEmpty()) return;
        const auto idx = static_cast<std::size_t>(payroll_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt());
        if (idx >= sheet_.reports.size()) return;
        const PayrollReport& r = sheet_.reports[idx];
        payrollLines_->setRowCount(static_cast<int>(r.lines.size()));
        int row = 0;
        for (const PayrollLine& line : r.lines) {
            const bool hourly = line.kind == PayrollLine::Kind::HOURLY;
            ui::setCell(payrollLines_, row, 0, Format::dateOnly(line.date));
            ui::setCell(payrollLines_, row, 1, Format::qs(line.title));
            ui::setCell(payrollLines_, row, 2, hourly ? Format::hours(line.hours) : QStringLiteral("—"));
            ui::setCell(payrollLines_, row, 3, hourly ? QStringLiteral("—") : Format::percent(line.percent));
            ui::setCell(payrollLines_, row, 4, Format::money(line.amount));
            ++row;
        }
    });
    return w;
}

QWidget* ReportsPage::buildResultTab() {
    auto* w = new QWidget(this);
    auto* l = new QVBoxLayout(w);
    resultLabel_ = ui::label(QString(), nullptr, w);
    l->addWidget(resultLabel_);
    l->addStretch(1);
    return w;
}

QWidget* ReportsPage::buildEfficiencyTab() {
    auto* w = new QWidget(this);
    auto* l = new QVBoxLayout(w);
    efficiencySummary_ = ui::label(QString(), nullptr, w);
    efficiencySummary_->setWordWrap(true);
    l->addWidget(efficiencySummary_);
    efficiency_ = ui::table({ Format::ru("Показатель"), Format::ru("Фактические назначения"), Format::ru("Модель: умный подбор"), Format::ru("Модель: первый по ID") }, w);
    l->addWidget(efficiency_, 1);
    l->addWidget(ui::label(Format::ru("Фактическая нагрузка по инженерам и дням"), nullptr, w));
    engineerDays_ = ui::table({Format::ru("Дата"), Format::ru("Звукорежиссёр"), Format::ru("Сессий"),
        Format::ru("Работа"), Format::ru("Присутствие"), Format::ru("Перерывы")}, w);
    l->addWidget(engineerDays_, 1);
    return w;
}

QWidget* ReportsPage::buildFailuresTab() {
    auto* w = new QWidget(this);
    auto* l = new QVBoxLayout(w);
    failures_ = ui::table({ Format::ru("Время"), Format::ru("Кто"), Format::ru("Событие") }, w);
    l->addWidget(failures_, 1);
    return w;
}

void ReportsPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ADMIN) return;
    const DateTime from = Format::fromQDate(from_->date());
    const DateTime to = Format::fromQDate(to_->date());
    fillRevenue(from, to);
    fillPayroll(from, to);
    fillResult(from, to);
    fillEfficiency(from, to);
    fillFailures(from, to);
}

void ReportsPage::fillRevenue(const DateTime& from, const DateTime& to) {
    RevenueReport r;
    if (!ui::guarded(this, [this, &r, &from, &to]() { r = context_.reports().revenue(from, to); })) return;
    revenueSummary_->setText(Format::ru("Чистая выручка: %1 · заказов: %2 · средний чек: %3\nВыручка %4, возвраты %5")
                                 .arg(Format::money(r.net)).arg(r.orders).arg(Format::money(r.averageCheck), Format::money(r.gross), Format::money(r.refunds)));
    std::vector<std::pair<QString, double>> data;
    for (const DayRevenue& d : r.byDay) data.emplace_back(QStringLiteral("%1.%2").arg(d.day.day(), 2, 10, QLatin1Char('0')).arg(d.day.month(), 2, 10, QLatin1Char('0')), d.net);
    chart_->setData(std::move(data), Format::ru("BYN"));
    byService_->setRowCount(static_cast<int>(r.byService.size()));
    int row = 0;
    for (const RevenueLine& line : r.byService) {
        ui::setCell(byService_, row, 0, Format::qs(line.name));
        ui::setCell(byService_, row, 1, QString::number(line.items));
        ui::setCell(byService_, row, 2, Format::money(line.gross));
        ui::setCell(byService_, row, 3, Format::money(line.refunds));
        ui::setCell(byService_, row, 4, Format::money(line.net()));
        ++row;
    }
}

void ReportsPage::fillPayroll(const DateTime& from, const DateTime& to) {
    if (!ui::guarded(this, [this, &from, &to]() { sheet_ = context_.reports().payrollSheet(from, to, context_.now()); })) return;
    payrollTotal_->setText(Format::ru("Оплата труда за период: %1").arg(Format::money(sheet_.total)));
    payroll_->setRowCount(static_cast<int>(sheet_.reports.size()));
    int row = 0;
    for (const PayrollReport& r : sheet_.reports) {
        ui::setCell(payroll_, row, 0, Format::qs(r.name), row);
        ui::setCell(payroll_, row, 1, Format::hours(r.hours));
        ui::setCell(payroll_, row, 2, Format::money(r.hourlyTotal));
        ui::setCell(payroll_, row, 3, Format::money(r.perTrackTotal));
        ui::setCell(payroll_, row, 4, Format::money(r.total));
        ++row;
    }
    payrollLines_->setRowCount(0);
}

void ReportsPage::fillResult(const DateTime& from, const DateTime& to) {
    StudioResult r;
    if (!ui::guarded(this, [this, &r, &from, &to]() { r = context_.reports().studioResult(from, to, context_.now()); })) return;
    resultLabel_->setText(Format::ru("Выручка (чистая): %1\nОплата труда: %2\nРезультат студии: %3")
                              .arg(Format::money(r.revenue), Format::money(r.payroll), Format::money(r.result)));
}

void ReportsPage::fillEfficiency(const DateTime& from, const DateTime& to) {
    EfficiencyReport e;
    if (!ui::guarded(this, [this, &e, &from, &to]() { e = context_.reports().efficiency(from, to); })) return;
    efficiencySummary_->setText(Format::ru("Подтверждённых сессий с инженером: %1 (включая будущие). "
        "Разница выходов: первый по ID минус умная модель = %2. Ноль означает одинаковое число выходов.\n"
        "Факт — текущие назначения, модели заново распределяют те же сессии по порядку ID, не изменяя расписание. "
        "Первый по ID выбирает допустимого инженера с меньшим ID; умный учитывает прирост присутствия и нагрузку.\n"
        "Один выход — один инженер в один день. Время суммируется по всем инженерам: присутствие — от первой "
        "до последней сессии за день; работа — длительности сессий; перерывы — разница." )
        .arg(e.sessionsConsidered).arg(e.engineerDaysSaved));
    fillEngineerDays(e);
    struct Row {
        QString name;
        long long a;
        long long s;
        long long n;
        bool minutes;
    };
    const std::vector<Row> rows = {
        { Format::ru("Сеансов распределено"), e.actual.sessions, e.smart.sessions, e.naive.sessions, false },
        { Format::ru("Не нашлось исполнителя"), e.actual.unassigned, e.smart.unassigned, e.naive.unassigned, false },
        { Format::ru("Выходов звукорежиссёров в студию"), e.actual.engineerDays, e.smart.engineerDays, e.naive.engineerDays, false },
        { Format::ru("Разных звукорежиссёров"), e.actual.engineersUsed, e.smart.engineersUsed, e.naive.engineersUsed, false },
        { Format::ru("Присутствие всех инженеров"), e.actual.presenceMinutes, e.smart.presenceMinutes, e.naive.presenceMinutes, true },
        { Format::ru("Работа всех инженеров"), e.actual.loadMinutes, e.smart.loadMinutes, e.naive.loadMinutes, true },
        { Format::ru("Простои между сеансами"), e.actual.idleMinutes, e.smart.idleMinutes, e.naive.idleMinutes, true },
    };
    efficiency_->setRowCount(static_cast<int>(rows.size()));
    int row = 0;
    for (const Row& r : rows) {
        const auto text = [&](long long v) { return r.minutes ? Format::minutes(v) : QString::number(v); };
        ui::setCell(efficiency_, row, 0, r.name);
        ui::setCell(efficiency_, row, 1, text(r.a));
        ui::setCell(efficiency_, row, 2, text(r.s));
        ui::setCell(efficiency_, row, 3, text(r.n));
        ++row;
    }
}

void ReportsPage::fillEngineerDays(const EfficiencyReport& report) {
    engineerDays_->setRowCount(static_cast<int>(report.actualDays.size()));
    int row = 0;
    for (const EngineerDayReport& day : report.actualDays) {
        const auto* engineer = context_.studio().queries().engineers().find(day.engineerId);
        const QString name = engineer ? Format::qs(engineer->getName()) : QString::number(day.engineerId);
        ui::setCell(engineerDays_, row, 0, Format::toQDate(day.day).toString(QStringLiteral("dd.MM.yyyy")));
        ui::setCell(engineerDays_, row, 1, name);
        ui::setCell(engineerDays_, row, 2, QString::number(day.sessions));
        ui::setCell(engineerDays_, row, 3, Format::minutes(day.loadMinutes));
        ui::setCell(engineerDays_, row, 4, Format::minutes(day.presenceMinutes));
        ui::setCell(engineerDays_, row, 5, Format::minutes(day.presenceMinutes - day.loadMinutes));
        ++row;
    }
}

void ReportsPage::fillFailures(const DateTime& from, const DateTime& to) {
    std::vector<const AuditEntry*> log;
    if (!ui::guarded(this, [this, &log, &from, &to]() { log = context_.reports().failureLog(from, to); })) return;
    failures_->setRowCount(static_cast<int>(log.size()));
    int row = 0;
    for (const AuditEntry* e : log) {
        ui::setCell(failures_, row, 0, Format::dateTime(e->getTime()));
        ui::setCell(failures_, row, 1, Format::qs(e->getActor()));
        ui::setCell(failures_, row, 2, Format::qs(e->getText()));
        ++row;
    }
    failures_->resizeRowsToContents();
}
