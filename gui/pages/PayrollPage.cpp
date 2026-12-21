#include "PayrollPage.h"

#include <memory>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

PayrollPage::PayrollPage(AppContext& context, QWidget* parent) : PageBase(parent), context_(context) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Мои начисления"), Format::ru("Учитываются состоявшиеся сеансы и выполненные заказы"), nullptr, this));
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    const QDate today = QDate::currentDate();
    from_ = new QDateEdit(QDate(today.year(), today.month(), 1), this);
    to_ = new QDateEdit(today, this);
    for (QDateEdit* e : { from_, to_ }) {
        e->setCalendarPopup(true);
        e->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    }
    auto* apply = ui::button(Format::ru("Показать"), "primary", this);
    bar->addWidget(ui::label(Format::ru("С"), nullptr, this));
    bar->addWidget(from_);
    bar->addWidget(ui::label(Format::ru("по"), nullptr, this));
    bar->addWidget(to_);
    bar->addWidget(apply);
    bar->addStretch(1);
    root->addLayout(barOwner.release());
    summary_ = ui::label(QString(), "price", this);
    root->addWidget(summary_);
    table_ = ui::table({ Format::ru("Дата"), Format::ru("Основание"), Format::ru("Часы"), Format::ru("База"), Format::ru("Процент"), Format::ru("Начислено") }, this);
    root->addWidget(table_, 1);
    connect(apply, &QPushButton::clicked, this, &PayrollPage::refresh);
}

void PayrollPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ENGINEER) return;
    PayrollReport report;
    if (!ui::guarded(this, [this, &report]() {
            report = context_.reports().myPayroll(Format::fromQDate(from_->date()), Format::fromQDate(to_->date()), context_.now());
        }))
        return;
    summary_->setText(Format::ru("Итого: %1 (за часы %2, за треки %3)").arg(Format::money(report.total), Format::money(report.hourlyTotal), Format::money(report.perTrackTotal)));
    table_->setRowCount(static_cast<int>(report.lines.size()));
    int row = 0;
    for (const PayrollLine& l : report.lines) {
        const bool hourly = l.kind == PayrollLine::Kind::HOURLY;
        ui::setCell(table_, row, 0, Format::dateOnly(l.date));
        ui::setCell(table_, row, 1, Format::qs(l.title));
        ui::setCell(table_, row, 2, hourly ? Format::hours(l.hours) : QStringLiteral("—"));
        ui::setCell(table_, row, 3, hourly ? Format::ru("%1 в час").arg(Format::money(l.base)) : Format::money(l.base));
        ui::setCell(table_, row, 4, hourly ? QStringLiteral("—") : Format::percent(l.percent));
        ui::setCell(table_, row, 5, Format::money(l.amount));
        ++row;
    }
    table_->resizeRowsToContents();
}
