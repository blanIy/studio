#include "SlotPickerDialog.h"

#include <memory>
#include <algorithm>

#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "MonthGrid.h"
#include "UiKit.h"

namespace {

constexpr int kTimeColumns = 6;
constexpr int kNearestScanDays = 30;
constexpr std::size_t kNearestCount = 5;

}  // namespace

SlotPickerDialog::SlotPickerDialog(AppContext& context, const ThemeManager& themeManager, const SlotQuery& query,
                                   QWidget* parent)
    : QDialog(parent), context_(context), query_(query) {
    Q_UNUSED(themeManager)
    setWindowTitle(Format::ru("Выбор даты и времени"));
    setMinimumSize(560, 520);
    today_ = Format::toQDate(context_.now());

    auto* outer = new QVBoxLayout(this);
    auto* content = new QWidget(this);
    auto* root = new QVBoxLayout(content);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(12);

    auto* pickerCard = new QFrame(content);
    pickerCard->setObjectName(QStringLiteral("PickerCard"));
    auto* cardLayout = new QVBoxLayout(pickerCard);
    cardLayout->setContentsMargins(16, 16, 16, 16);
    cardLayout->setSpacing(12);

    month_ = new MonthGrid(today_, pickerCard);
    month_->setAvailability([this](const QDate& d) {
        if (query_.roomFixed || query_.roomId != 0) return !slotsFor(query_.roomId, d).empty();
        return false;
    });
    cardLayout->addWidget(month_);

    hintLabel_ = ui::label(Format::ru("Выберите день"), "caption", pickerCard);
    cardLayout->addWidget(hintLabel_);
    auto timeGridOwner = std::make_unique<QGridLayout>();
    timeGrid_ = timeGridOwner.get();
    timeGrid_->setSpacing(6);
    cardLayout->addLayout(timeGridOwner.release());
    root->addWidget(pickerCard);

    auto* nearestBtn = ui::button(Format::ru("Ближайшие свободные окна"), "secondary", content);
    root->addWidget(nearestBtn);
    nearestBox_ = new QWidget(content);
    new QVBoxLayout(nearestBox_);
    nearestBox_->hide();
    root->addWidget(nearestBox_);

    chosenLabel_ = ui::label(Format::ru("Время не выбрано"), "caption", content);
    root->addWidget(chosenLabel_);
    root->addStretch(1);

    outer->addWidget(ui::scroll(content, this), 1);

    auto* buttons = new QDialogButtonBox(this);
    okBtn_ = buttons->addButton(Format::ru("Выбрать"), QDialogButtonBox::AcceptRole);
    okBtn_->setProperty("variant", QStringLiteral("primary"));
    okBtn_->setEnabled(false);
    QPushButton* cancel = buttons->addButton(Format::ru("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", QStringLiteral("secondary"));
    outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(month_, &MonthGrid::dayClicked, this, &SlotPickerDialog::showDay);
    connect(nearestBtn, &QPushButton::clicked, this, &SlotPickerDialog::showNearest);
}

std::vector<DateTime> SlotPickerDialog::slotsFor(int roomId, const QDate& day) const {
    const Studio& st = context_.studio();
    const DateTime dayStart = Format::fromQDate(day);
    SlotOptions opt;
    opt.skill = query_.skill;
    opt.clientId = query_.clientId;

    std::vector<DateTime> all;
    if (!query_.needsEngineer) {
        all = st.schedule().freeSlots(roomId, 0, dayStart, query_.hours, opt);
    }
    else if (query_.engineerId == 0) {
        all = st.schedule().freeSlotsAnyEngineer(roomId, dayStart, query_.hours, opt);
    }
    else {
        all = st.schedule().freeSlots(roomId, query_.engineerId, dayStart, query_.hours, opt);
    }
    const DateTime now = context_.now();
    std::vector<DateTime> result;
    for (const DateTime& s : all)
        if (s > now) result.push_back(s);
    return result;
}

void SlotPickerDialog::showDay(const QDate& day) {
    day_ = day;
    for (QPushButton* b : timeButtons_) {
        b->hide();
        b->deleteLater();
    }
    timeButtons_.clear();

    const std::vector<DateTime> free = slotsFor(query_.roomId, day);
    hintLabel_->setText(free.empty() ? Format::ru("На этот день свободных окон нет")
                                     : Format::ru("Свободное начало (длительность %1)").arg(Format::hours(query_.hours)));

    constexpr int kStepMinutes = Studio::kSlotStepMinutes;
    const int lastStart = Studio::kCloseHour * 60 - static_cast<int>(query_.hours * 60.0);
    int index = 0;
    for (int m = Studio::kOpenHour * 60; m <= lastStart; m += kStepMinutes, ++index) {
        const DateTime start = Format::fromQDate(day, m);
        const bool isFree = std::ranges::find(free, start) != free.end();
        auto* b = new QPushButton(Format::timeOnly(start), this);
        b->setProperty("tile", QStringLiteral("time"));
        b->setEnabled(isFree);
        b->setCursor(Qt::PointingHandCursor);
        if (!isFree) b->setToolTip(Format::ru("Занято или недоступно"));
        timeGrid_->addWidget(b, index / kTimeColumns, index % kTimeColumns);
        timeButtons_.push_back(b);
        connect(b, &QPushButton::clicked, this, [this, start]() { chooseSlot(query_.roomId, start); });
    }
}

void SlotPickerDialog::chooseSlot(int roomId, const DateTime& start) {
    choice_ = SlotChoice{ roomId, start };
    chosenLabel_->setText(Format::ru("Выбрано: %1, %2").arg(Format::dateTime(start), Format::roomName(context_.studio(), roomId)));
    okBtn_->setEnabled(true);
    for (QPushButton* b : timeButtons_) {
        ui::setProp(b, "selected", b->text() == Format::timeOnly(start) && roomId == query_.roomId && day_ == Format::toQDate(start));
    }
}

void SlotPickerDialog::showNearest() {
    auto* layout = qobject_cast<QVBoxLayout*>(nearestBox_->layout());
    ui::clearLayout(layout);

    struct Found {
        DateTime start;
        int roomId = 0;
    };
    std::vector<Found> found;
    std::vector<int> rooms;
    if (query_.roomFixed) {
        rooms.push_back(query_.roomId);
    }
    else {
        for (const StudioRoom& r : context_.studio().queries().rooms())
            if (context_.studio().schedule().roomIsUsable(r.getId())) rooms.push_back(r.getId());
    }
    for (int roomId : rooms) {
        std::size_t perRoom = 0;
        for (int d = 0; d < kNearestScanDays; ++d) {
            if (perRoom >= kNearestCount) break;
            const auto daySlots = slotsFor(roomId, today_.addDays(d));
            if (!daySlots.empty()) {
                found.emplace_back(daySlots.front(), roomId);
                ++perRoom;
            }
        }
    }
    std::ranges::sort(found, [](const Found& a, const Found& b) { return a.start < b.start; });
    if (found.size() > kNearestCount) found.resize(kNearestCount);

    if (found.empty()) {
        layout->addWidget(ui::label(Format::ru("В ближайшие 30 дней свободных окон нет"), "caption", nearestBox_));
    }
    for (const Found& f : found) {
        auto* b = ui::button(Format::ru("%1 — %2").arg(Format::dateTime(f.start), Format::roomName(context_.studio(), f.roomId)),
                             "ghost", nearestBox_);
        layout->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, f]() {
            query_.roomId = f.roomId;
            month_->setMonth(Format::toQDate(f.start));
            month_->setSelected(Format::toQDate(f.start));
            showDay(Format::toQDate(f.start));
            chooseSlot(f.roomId, f.start);
        });
    }
    nearestBox_->show();
}
