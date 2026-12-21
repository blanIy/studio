#include "MonthGrid.h"

#include <memory>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "Format.h"
#include "UiKit.h"

namespace {

constexpr int kWeeks = 6;
constexpr int kDaysInWeek = 7;
constexpr int kMaxMonthsAhead = 12;

}  // namespace

MonthGrid::MonthGrid(const QDate& today, QWidget* parent)
    : QWidget(parent), today_(today), month_(QDate(today.year(), today.month(), 1)) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);

    auto headOwner = std::make_unique<QHBoxLayout>();
    auto* head = headOwner.get();
    titleLabel_ = ui::label(QString(), "h2", this);
    head->addWidget(titleLabel_, 1);
    prevBtn_ = ui::button(QString::fromUtf8("˄"), "ghost", this);
    nextBtn_ = ui::button(QString::fromUtf8("˅"), "ghost", this);
    for (QPushButton* b : { prevBtn_, nextBtn_ }) {
        QFont f = b->font();
        f.setPointSize(f.pointSize() + 4);
        f.setBold(true);
        b->setFont(f);
    }
    prevBtn_->setToolTip(Format::ru("Предыдущий месяц"));
    nextBtn_->setToolTip(Format::ru("Следующий месяц"));
    head->addWidget(prevBtn_);
    head->addWidget(nextBtn_);
    root->addLayout(headOwner.release());

    auto gridOwner = std::make_unique<QGridLayout>();
    grid_ = gridOwner.get();
    grid_->setSpacing(6);
    root->addLayout(gridOwner.release());

    const QLocale ru(QLocale::Russian);
    for (int c = 0; c < kDaysInWeek; ++c) {
        auto* wd = ui::label(ru.dayName(c + 1, QLocale::ShortFormat), "caption", this);
        wd->setAlignment(Qt::AlignCenter);
        grid_->addWidget(wd, 0, c);
        grid_->setColumnStretch(c, 1);
    }
    for (int r = 0; r < kWeeks; ++r) {
        for (int c = 0; c < kDaysInWeek; ++c) {
            auto* tile = new QPushButton(this);
            tile->setProperty("tile", QStringLiteral("day"));
            tile->setCursor(Qt::PointingHandCursor);
            tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            grid_->addWidget(tile, r + 1, c);
            tiles_.push_back(tile);
            connect(tile, &QPushButton::clicked, this, [this, tile]() {
                const QDate d = tile->property("date").toDate();
                if (d.isValid()) {
                    selected_ = d;
                    rebuild();
                    emit dayClicked(d);
                }
            });
        }
    }
    connect(prevBtn_, &QPushButton::clicked, this, [this]() { shiftMonth(-1); });
    connect(nextBtn_, &QPushButton::clicked, this, [this]() { shiftMonth(1); });
    rebuild();
}

void MonthGrid::setAvailability(Availability fn) {
    availability_ = std::move(fn);
    rebuild();
}

void MonthGrid::setMonth(const QDate& anyDayOfMonth) {
    month_ = QDate(anyDayOfMonth.year(), anyDayOfMonth.month(), 1);
    rebuild();
}

void MonthGrid::setSelected(const QDate& day) {
    selected_ = day;
    rebuild();
}

void MonthGrid::shiftMonth(int delta) {
    const QDate target = month_.addMonths(delta);
    if (const QDate first(today_.year(), today_.month(), 1); target < first || target > first.addMonths(kMaxMonthsAhead)) return;
    month_ = target;
    rebuild();
}

void MonthGrid::rebuild() {
    const QLocale ru(QLocale::Russian);
    const QString monthName = ru.standaloneMonthName(month_.month(), QLocale::LongFormat);
    titleLabel_->setText(QStringLiteral("%1 %2").arg(monthName.left(1).toUpper() + monthName.mid(1)).arg(month_.year()));

    const QDate first(today_.year(), today_.month(), 1);
    prevBtn_->setEnabled(month_ > first);
    nextBtn_->setEnabled(month_ < first.addMonths(kMaxMonthsAhead));

    const QDate start = month_.addDays(-(month_.dayOfWeek() - 1));
    for (int i = 0; i < static_cast<int>(tiles_.size()); ++i) {
        QPushButton* tile = tiles_[static_cast<std::size_t>(i)];
        const QDate d = start.addDays(i);
        tile->setText(QString::number(d.day()));
        tile->setProperty("date", d);

        auto state = QStringLiteral("free");
        bool enabled = true;
        QString tip;
        if (d.month() != month_.month()) {
            state = QStringLiteral("outside");
            enabled = false;
        }
        else if (d < today_) {
            state = QStringLiteral("past");
            enabled = false;
        }
        else if (availability_ && !availability_(d)) {
            state = QStringLiteral("full");
            enabled = false;
            tip = Format::ru("На этот день нет свободных окон");
        }
        else if (d == today_) {
            state = QStringLiteral("today");
        }
        tile->setEnabled(enabled);
        tile->setToolTip(tip);
        tile->setProperty("dayState", state);
        ui::setProp(tile, "selected", enabled && d == selected_);
    }
}
