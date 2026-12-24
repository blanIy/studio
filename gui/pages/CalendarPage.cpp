#include "CalendarPage.h"

#include <cstdio>
#include <algorithm>
#include <cmath>

#include <QColor>
#include <QDate>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

#include "FormDialog.h"
#include "Format.h"
#include "UiKit.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPen>
#include <QPushButton>
#include <QRectF>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QVBoxLayout>
#include <QComboBox>

#include "AppContext.h"
#include "DateTime.h"
#include "Exceptions.h"
#include "Icons.h"
#include "PageHeader.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"
#include "User.h"

namespace {

    constexpr int kStartMinutes = Studio::kOpenHour * 60;
    constexpr int kEndMinutes = Studio::kCloseHour * 60;
    constexpr int kStepMinutes = 30;
    constexpr int kTotalSlots = (kEndMinutes - kStartMinutes) / kStepMinutes;
    constexpr int kHeaderHeight = 42;
    constexpr int kTimeColWidth = 64;
    constexpr int kSlotHeight = 24;

    std::vector<int> visibleRoomIds(const std::vector<const Session*>& sessions) {
        std::vector<int> ids;
        for (const Session* session : sessions) ids.push_back(session->roomId());
        std::ranges::sort(ids);
        const auto duplicates = std::ranges::unique(ids);
        ids.erase(duplicates.begin(), duplicates.end());
        return ids;
    }

}

WeekScheduleGrid::WeekScheduleGrid(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QWidget(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(kHeaderHeight + kTotalSlots * kSlotHeight + 8);
    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) {
        update();
        });
}

void WeekScheduleGrid::setWeekStart(const QDate& monday) {
    weekStart_ = monday;
    recomputeFreeSlots();
    update();
}

void WeekScheduleGrid::setRoomFilter(int roomId) {
    roomFilter_ = roomId;
    refreshData();
}

void WeekScheduleGrid::setFreeSlotsEnabled(bool enabled, int roomId, int engineerId, double hours) {
    highlightFree_ = enabled;
    freeRoomId_ = roomId;
    freeEngineerId_ = engineerId;
    freeHours_ = hours;
    recomputeFreeSlots();
    update();
}

void WeekScheduleGrid::refreshData() {
    visibleSessions_.clear();
    setMinimumWidth(760);
    const User* user = context_.auth().currentUser();
    if (!user || !weekStart_.isValid()) {
        recomputeFreeSlots();
        update();
        return;
    }

    const QDate nextMonday = weekStart_.addDays(7);
    const DateTime fromDt(weekStart_.year(), weekStart_.month(), weekStart_.day(), 0, 0);
    const DateTime toDt(nextMonday.year(), nextMonday.month(), nextMonday.day(), 0, 0);

    const auto rangeSessions = context_.studio().queries().sessionsBetween(fromDt, toDt);
    const Role role = user->getRole();
    const int personId = user->getLinkedPersonId();

    for (const Session* s : rangeSessions) {
        if (role == Role::CLIENT && s->clientId() != personId) {
            continue;
        }
        if (role == Role::ENGINEER && s->engineerId() != personId) {
            continue;
        }
        if (roomFilter_ != 0 && s->roomId() != roomFilter_) {
            continue;
        }
        visibleSessions_.push_back(s);
    }
    const auto rooms = visibleRoomIds(visibleSessions_);
    const int lanes = std::max(1, static_cast<int>(rooms.size()));
    setMinimumWidth(lanes == 1 ? 760 : kTimeColWidth + 7 * lanes * 128);

    recomputeFreeSlots();
    update();
}

void WeekScheduleGrid::recomputeFreeSlots() {
    freeSlots_.clear();
    if (!highlightFree_ || !weekStart_.isValid() || freeRoomId_ == 0 || freeEngineerId_ == 0) {
        return;
    }

    const Studio& st = context_.studio();
    if (const auto durMins = static_cast<int>(std::llround(freeHours_ * 60.0)); durMins < 30 || durMins > 12 * 60) {
        return;
    }

    for (int d = 0; d < 7; ++d) {
        const QDate day = weekStart_.addDays(d);
        const DateTime dayDt(day.year(), day.month(), day.day(), 0, 0);
        try {
            const auto slotOpt = st.schedule().findFreeSlot(freeRoomId_, freeEngineerId_, dayDt, freeHours_);
            if (slotOpt.has_value()) {
                const int startM = slotOpt->minuteOfDay();
                freeSlots_.emplace_back(day, startM, QRectF());
            }
        }
        catch (const StudioException&) {
            std::fputs("gui/pages/CalendarPage.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
        }
    }
}

QSize WeekScheduleGrid::sizeHint() const {
    return QSize(760, kHeaderHeight + kTotalSlots * kSlotHeight + 8);
}

QColor WeekScheduleGrid::sessionFillColor(const Session& s) const {
    if (s.status() == SessionStatus::PLANNED) {
        return themeManager_.color(QStringLiteral("warning"));
    }
    switch (s.type()) {
        using enum SessionType;
    case RECORDING:
        return themeManager_.color(QStringLiteral("accent"));
    case MIXING:
        return themeManager_.color(QStringLiteral("info"));
    case MASTERING:
        return themeManager_.color(QStringLiteral("success"));
    case REHEARSAL:
    default:
        return themeManager_.color(QStringLiteral("accent_hover"));
    }
}

void WeekScheduleGrid::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    blocks_.clear();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor surfaceCol = themeManager_.color(QStringLiteral("surface"));
    const QColor surface2Col = themeManager_.color(QStringLiteral("surface2"));
    const QColor borderCol = themeManager_.color(QStringLiteral("border"));
    const QColor textCol = themeManager_.color(QStringLiteral("text"));
    const QColor mutedCol = themeManager_.color(QStringLiteral("muted"));
    const QColor accentCol = themeManager_.color(QStringLiteral("accent"));
    const QColor successCol = themeManager_.color(QStringLiteral("success"));
    const QColor onAccentCol = themeManager_.color(QStringLiteral("on_accent"));

    const QRectF fullRect = rect();
    painter.fillRect(fullRect, surfaceCol);

    const qreal gridLeft = kTimeColWidth;
    const qreal gridTop = kHeaderHeight;
    const qreal gridWidth = std::max(140.0, static_cast<qreal>(width()) - gridLeft);
    const qreal colWidth = gridWidth / 7.0;
    const qreal gridHeight = kTotalSlots * kSlotHeight;

    painter.fillRect(QRectF(0.0, 0.0, fullRect.width(), gridTop), surface2Col);

    const QLocale ruLocale(QLocale::Russian);
    const QDate today = QDate::currentDate();

    QFont dayFont = font();
    dayFont.setBold(true);
    dayFont.setPointSize(9);

    QFont timeFont = font();
    timeFont.setPointSize(8);

    for (int d = 0; d < 7; ++d) {
        const QDate day = weekStart_.addDays(d);
        const qreal x0 = gridLeft + d * colWidth;

        if (day == today) {
            QColor todayTint = accentCol;
            todayTint.setAlpha(themeManager_.mode() == ThemeMode::Dark ? 45 : 28);
            painter.fillRect(QRectF(x0, 0.0, colWidth, gridTop), todayTint);
        }

        painter.setPen(QPen(borderCol, 1.0));
        painter.drawLine(QPointF(x0, 0.0), QPointF(x0, gridTop + gridHeight));

        painter.setPen(day == today ? accentCol : textCol);
        painter.setFont(dayFont);
        const QString title = ruLocale.toString(day, QStringLiteral("ddd, d MMM"));
        painter.drawText(QRectF(x0 + 4.0, 0.0, colWidth - 8.0, gridTop), Qt::AlignCenter, title);
    }

    painter.setPen(QPen(borderCol, 1.0));
    painter.drawLine(QPointF(0.0, gridTop), QPointF(fullRect.width(), gridTop));

    for (int slot = 0; slot <= kTotalSlots; ++slot) {
        const int mins = kStartMinutes + slot * kStepMinutes;
        const qreal y = gridTop + slot * kSlotHeight;
        const bool isHour = (mins % 60 == 0);

        QPen linePen(borderCol, isHour ? 1.0 : 0.5);
        if (!isHour) {
            linePen.setStyle(Qt::DashLine);
        }
        painter.setPen(linePen);
        painter.drawLine(QPointF(0.0, y), QPointF(fullRect.width(), y));

        if (isHour && slot < kTotalSlots) {
            const int h = mins / 60;
            painter.setPen(mutedCol);
            painter.setFont(timeFont);
            const QString timeStr = QString::fromUtf8("%1:00").arg(h, 2, 10, QLatin1Char('0'));
            painter.drawText(QRectF(4.0, y + 2.0, gridLeft - 10.0, 18.0), Qt::AlignRight | Qt::AlignTop, timeStr);
        }
    }

    if (highlightFree_) drawFreeSlots(painter, gridLeft, gridTop, colWidth, successCol);

    drawSessionBlocks(painter, gridLeft, gridTop, colWidth, onAccentCol);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(borderCol, 1.0));
    painter.drawRect(QRectF(0.5, 0.5, width() - 1.0, height() - 1.0));
}

void WeekScheduleGrid::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const QPointF pt = event->position();
        for (auto it = blocks_.rbegin(); it != blocks_.rend(); ++it) {
            if (it->rect.contains(pt)) {
                emit sessionClicked(it->session);
                return;
            }
        }
    }
    QWidget::mousePressEvent(event);
}

CalendarPage::CalendarPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->setSpacing(14);

    auto* navControls = new QWidget(this);
    auto* navLayout = new QHBoxLayout(navControls);
    navLayout->setContentsMargins(0, 0, 0, 0);
    navLayout->setSpacing(8);

    prevWeekBtn_ = new QPushButton(QString::fromUtf8("‹"), navControls);
    prevWeekBtn_->setFixedSize(36, 36);
    navLayout->addWidget(prevWeekBtn_);

    todayBtn_ = new QPushButton(QString::fromUtf8("Сегодня"), navControls);
    todayBtn_->setProperty("variant", QStringLiteral("secondary"));
    navLayout->addWidget(todayBtn_);

    nextWeekBtn_ = new QPushButton(QString::fromUtf8("›"), navControls);
    nextWeekBtn_->setFixedSize(36, 36);
    navLayout->addWidget(nextWeekBtn_);

    weekRangeLabel_ = new QLabel(navControls);
    weekRangeLabel_->setProperty("role", QStringLiteral("h2"));
    navLayout->addWidget(weekRangeLabel_);

    navLayout->addStretch(1);

    auto* roomLbl = new QLabel(QString::fromUtf8("Зал:"), navControls);
    navLayout->addWidget(roomLbl);

    roomFilterCombo_ = new QComboBox(navControls);
    roomFilterCombo_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    navLayout->addWidget(roomFilterCombo_);

    auto* header = new PageHeader(
        QString::fromUtf8("Календарь"),
        QString::fromUtf8("Недельная сетка сессий студии (08:00–24:00, шаг 30 мин)"),
        navControls,
        this);
    rootLayout->addWidget(header);

    freeSlotBar_ = new QFrame(this);
    freeSlotBar_->setObjectName(QStringLiteral("CardFrame"));
    freeSlotBar_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* freeLayout = new QHBoxLayout(freeSlotBar_);
    freeLayout->setContentsMargins(14, 10, 14, 10);
    freeLayout->setSpacing(10);

    freeSlotsBtn_ = new QPushButton(QString::fromUtf8("Свободное время"), freeSlotBar_);
    freeSlotsBtn_->setCheckable(true);
    freeSlotsBtn_->setProperty("variant", QStringLiteral("secondary"));
    freeLayout->addWidget(freeSlotsBtn_);

    freeLayout->addWidget(new QLabel(QString::fromUtf8("Зал:"), freeSlotBar_));
    freeRoomCombo_ = new QComboBox(freeSlotBar_);
    freeLayout->addWidget(freeRoomCombo_);

    freeLayout->addWidget(new QLabel(QString::fromUtf8("Инженер:"), freeSlotBar_));
    freeEngineerCombo_ = new QComboBox(freeSlotBar_);
    freeLayout->addWidget(freeEngineerCombo_);

    freeLayout->addWidget(new QLabel(QString::fromUtf8("Часы:"), freeSlotBar_));
    freeHoursCombo_ = new QComboBox(freeSlotBar_);
    freeHoursCombo_->addItem(QString::fromUtf8("0.5"), 0.5);
    freeHoursCombo_->addItem(QString::fromUtf8("1.0"), 1.0);
    freeHoursCombo_->addItem(QString::fromUtf8("1.5"), 1.5);
    freeHoursCombo_->addItem(QString::fromUtf8("2.0"), 2.0);
    freeHoursCombo_->addItem(QString::fromUtf8("3.0"), 3.0);
    freeHoursCombo_->addItem(QString::fromUtf8("4.0"), 4.0);
    freeHoursCombo_->setCurrentIndex(1);
    freeLayout->addWidget(freeHoursCombo_);

    freeHintLabel_ = new QLabel(QString::fromUtf8("Подсвечивает первый свободный слот каждого дня недели"), freeSlotBar_);
    freeHintLabel_->setProperty("role", QStringLiteral("caption"));
    freeHintLabel_->setWordWrap(true);
    freeLayout->addWidget(freeHintLabel_, 1);

    freeSlotBar_->hide();
    rootLayout->addWidget(freeSlotBar_);

    gridScrollArea_ = new QScrollArea(this);
    gridScrollArea_->setWidgetResizable(true);
    gridScrollArea_->setFrameShape(QFrame::NoFrame);
    gridScrollArea_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    scheduleGrid_ = new WeekScheduleGrid(context_, themeManager_, gridScrollArea_);
    gridScrollArea_->setWidget(scheduleGrid_);
    rootLayout->addWidget(gridScrollArea_, 1);

    currentMonday_ = mondayOf(AppContext::toQDateTime(context_.now()).date());

    connect(prevWeekBtn_, &QPushButton::clicked, this, &CalendarPage::onPrevWeek);
    connect(todayBtn_, &QPushButton::clicked, this, &CalendarPage::onTodayClicked);
    connect(nextWeekBtn_, &QPushButton::clicked, this, &CalendarPage::onNextWeek);
    connect(roomFilterCombo_, &QComboBox::currentIndexChanged, this, &CalendarPage::onRoomChanged);
    connect(freeSlotsBtn_, &QPushButton::toggled, this, &CalendarPage::onFreeSlotsToggled);
    connect(freeRoomCombo_, &QComboBox::currentIndexChanged, this, &CalendarPage::onFreeSlotParamsChanged);
    connect(freeEngineerCombo_, &QComboBox::currentIndexChanged, this, &CalendarPage::onFreeSlotParamsChanged);
    connect(freeHoursCombo_, &QComboBox::currentIndexChanged, this, &CalendarPage::onFreeSlotParamsChanged);
    connect(scheduleGrid_, &WeekScheduleGrid::sessionClicked, this, &CalendarPage::onSessionClicked);
}

QDate CalendarPage::mondayOf(const QDate& date) {
    if (!date.isValid()) return QDate::currentDate();
    const int offset = date.dayOfWeek() - Qt::Monday;
    return date.addDays(-offset);
}

void CalendarPage::updateWeekLabel() {
    const QLocale ruLocale(QLocale::Russian);
    const QDate sunday = currentMonday_.addDays(6);
    weekRangeLabel_->setText(QString::fromUtf8("%1 — %2")
        .arg(ruLocale.toString(currentMonday_, QStringLiteral("d MMM yyyy")),
            ruLocale.toString(sunday, QStringLiteral("d MMM yyyy"))));
}

void CalendarPage::populateFilterCombos() {
    const int prevRoomId = roomFilterCombo_->currentData().isValid() ? roomFilterCombo_->currentData().toInt() : 0;
    const int prevFreeRoomId = freeRoomCombo_->currentData().isValid() ? freeRoomCombo_->currentData().toInt() : 0;
    const int prevFreeEngId = freeEngineerCombo_->currentData().isValid() ? freeEngineerCombo_->currentData().toInt() : 0;

    roomFilterCombo_->blockSignals(true);
    roomFilterCombo_->clear();
    roomFilterCombo_->addItem(QString::fromUtf8("Все залы"), 0);

    freeRoomCombo_->blockSignals(true);
    freeRoomCombo_->clear();

    for (const StudioRoom& r : context_.studio().queries().rooms()) {
        const QString rName = QString::fromUtf8(r.getName().c_str());
        roomFilterCombo_->addItem(rName, r.getId());
        freeRoomCombo_->addItem(rName, r.getId());
    }

    int idx = roomFilterCombo_->findData(prevRoomId);
    roomFilterCombo_->setCurrentIndex(idx >= 0 ? idx : 0);
    roomFilterCombo_->blockSignals(false);

    idx = freeRoomCombo_->findData(prevFreeRoomId);
    int roomSelection = idx;
    if (roomSelection < 0) roomSelection = freeRoomCombo_->count() > 0 ? 0 : -1;
    freeRoomCombo_->setCurrentIndex(roomSelection);
    freeRoomCombo_->blockSignals(false);

    freeEngineerCombo_->blockSignals(true);
    freeEngineerCombo_->clear();
    for (const SoundEngineer& e : context_.studio().queries().engineers()) {
        freeEngineerCombo_->addItem(QString::fromUtf8(e.getName().c_str()), e.getId());
    }
    idx = freeEngineerCombo_->findData(prevFreeEngId);
    int engineerSelection = idx;
    if (engineerSelection < 0) engineerSelection = freeEngineerCombo_->count() > 0 ? 0 : -1;
    freeEngineerCombo_->setCurrentIndex(engineerSelection);
    freeEngineerCombo_->blockSignals(false);
}

void CalendarPage::refresh() {
    const User* user = context_.auth().currentUser();
    const bool isAdmin = user && user->getRole() == Role::ADMIN;
    freeSlotBar_->setVisible(isAdmin);

    if (!isAdmin && freeSlotsBtn_->isChecked()) {
        freeSlotsBtn_->setChecked(false);
    }

    populateFilterCombos();
    updateWeekLabel();

    const int roomId = roomFilterCombo_->currentData().isValid() ? roomFilterCombo_->currentData().toInt() : 0;
    scheduleGrid_->setWeekStart(currentMonday_);
    scheduleGrid_->setRoomFilter(roomId);

    if (isAdmin && freeSlotsBtn_->isChecked()) {
        onFreeSlotParamsChanged();
    }
    else {
        scheduleGrid_->setFreeSlotsEnabled(false, 0, 0, 1.0);
    }

    scheduleGrid_->refreshData();
}

void CalendarPage::onPrevWeek() {
    currentMonday_ = currentMonday_.addDays(-7);
    updateWeekLabel();
    scheduleGrid_->setWeekStart(currentMonday_);
    scheduleGrid_->refreshData();
}

void CalendarPage::onNextWeek() {
    currentMonday_ = currentMonday_.addDays(7);
    updateWeekLabel();
    scheduleGrid_->setWeekStart(currentMonday_);
    scheduleGrid_->refreshData();
}

void CalendarPage::onTodayClicked() {
    currentMonday_ = mondayOf(AppContext::toQDateTime(context_.now()).date());
    updateWeekLabel();
    scheduleGrid_->setWeekStart(currentMonday_);
    scheduleGrid_->refreshData();
}

void CalendarPage::onRoomChanged(int) {
    const int roomId = roomFilterCombo_->currentData().isValid() ? roomFilterCombo_->currentData().toInt() : 0;
    scheduleGrid_->setRoomFilter(roomId);
}

void CalendarPage::onFreeSlotsToggled(bool checked) {
    freeSlotsBtn_->setProperty("variant", checked ? QStringLiteral("primary") : QStringLiteral("secondary"));
    freeSlotsBtn_->style()->unpolish(freeSlotsBtn_);
    freeSlotsBtn_->style()->polish(freeSlotsBtn_);
    onFreeSlotParamsChanged();
}

void CalendarPage::onFreeSlotParamsChanged() {
    const bool enabled = freeSlotsBtn_->isChecked();
    const int rId = freeRoomCombo_->currentData().isValid() ? freeRoomCombo_->currentData().toInt() : 0;
    const int eId = freeEngineerCombo_->currentData().isValid() ? freeEngineerCombo_->currentData().toInt() : 0;
    const double hours = freeHoursCombo_->currentData().isValid() ? freeHoursCombo_->currentData().toDouble() : 1.0;

    if (enabled && (rId == 0 || eId == 0)) {
        freeHintLabel_->setText(QString::fromUtf8("Добавьте хотя бы один зал и звукорежиссёра для поиска слотов"));
        scheduleGrid_->setFreeSlotsEnabled(false, 0, 0, hours);
        return;
    }

    if (enabled) {
        freeHintLabel_->setText(QString::fromUtf8("Зелёным выделен первый доступный слот на каждый день"));
    }
    else {
        freeHintLabel_->setText(QString::fromUtf8("Подсвечивает первый свободный слот каждого дня недели"));
    }

    scheduleGrid_->setFreeSlotsEnabled(enabled, rId, eId, hours);
}

void CalendarPage::onSessionClicked(const Session* session) {
    if (!session) return;

    const Studio& st = context_.studio();
    const Client* client = st.queries().clients().find(session->clientId());
    const SoundEngineer* eng = st.queries().engineers().find(session->engineerId());
    const StudioRoom* room = st.queries().rooms().find(session->roomId());
    const Producer* prod = session->producerId() != 0 ? st.queries().producers().find(session->producerId()) : nullptr;
    const Project* proj = session->projectId() != 0 ? st.queries().projects().find(session->projectId()) : nullptr;

    QString costText;
    try {
        const double cost = st.schedule().calculateSessionCost(session->getId());
        costText = QString::fromUtf8("\nСтоимость: %1").arg(Format::money(cost));
    }
    catch (const StudioException&) {
        std::fputs("gui/pages/CalendarPage.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
    }

    const QString info = QString::fromUtf8(
        "Сессия #%1\n"
        "Тип: %2 (%3: %4)\n"
        "Статус: %5\n"
        "Начало: %6\n"
        "Окончание: %7 (%8 ч)\n"
        "Зал: %9\n"
        "Звукорежиссёр: %10\n"
        "Продюсер: %11\n"
        "Клиент: %12\n"
        "Проект: %13%14")
        .arg(session->getId())
        .arg(QString::fromUtf8(session->typeName().c_str()))
        .arg(QString::fromUtf8(session->paramLabel().c_str()))
        .arg(session->param())
        .arg(QString::fromUtf8(statusLabel(session->status()).c_str()))
        .arg(Format::dateTime(session->start()))
        .arg(Format::dateTime(session->end()))
        .arg(session->durationHours(), 0, 'f', 1)
        .arg(room ? QString::fromStdString(room->getName()) : QString::fromUtf8("Зал #%1").arg(session->roomId()))
        .arg(eng ? QString::fromStdString(eng->getName()) : QString::fromUtf8("Инженер #%1").arg(session->engineerId()))
        .arg(prod ? QString::fromStdString(prod->getName()) : QString::fromUtf8("Не назначен"))
        .arg(client ? QString::fromStdString(client->getName()) : QString::fromUtf8("Клиент #%1").arg(session->clientId()))
        .arg(proj ? QString::fromStdString(proj->getTitle()) : QString::fromUtf8("Без проекта"))
        .arg(costText);

    QMessageBox box(this);
    box.setWindowTitle(QString::fromUtf8("Карточка сессии #%1").arg(session->getId()));
    box.setText(info + (session->adminNote().empty() ? QString() : QString::fromUtf8("\nПримечание: %1").arg(Format::qs(session->adminNote()))));
    box.setIconPixmap(Icons::get(QStringLiteral("calendar"), themeManager_.color(QStringLiteral("accent")), 32).pixmap(32, 32));
    const QPushButton* editBtn = nullptr;
    if (const bool canEdit =
            context_.currentRole() == Role::ADMIN && session->status() != SessionStatus::CANCELLED && session->start() > context_.now();
        canEdit)
        editBtn = box.addButton(QString::fromUtf8("Изменить сеанс…"), QMessageBox::ActionRole);
    box.addButton(QString::fromUtf8("Закрыть"), QMessageBox::RejectRole);
    box.exec();
    if (editBtn != nullptr && box.clickedButton() == editBtn) editSession(session);
}

void CalendarPage::editSession(const Session* session) {
    const int id = session->getId();
    QMessageBox choose(this);
    choose.setWindowTitle(QString::fromUtf8("Изменение сеанса #%1").arg(id));
    choose.setText(QString::fromUtf8("Что сделать с сеансом? Причина обязательна: клиент увидит её в уведомлении."));
    const QPushButton* move = choose.addButton(QString::fromUtf8("Перенести"), QMessageBox::ActionRole);
    const QPushButton* reassign = choose.addButton(QString::fromUtf8("Сменить звукорежиссёра"), QMessageBox::ActionRole);
    const QPushButton* cancel = choose.addButton(QString::fromUtf8("Отменить сеанс"), QMessageBox::DestructiveRole);
    choose.addButton(QString::fromUtf8("Закрыть"), QMessageBox::RejectRole);
    choose.exec();
    const auto* clicked = choose.clickedButton();
    if (clicked != move && clicked != reassign && clicked != cancel) return;

    FormDialog dlg(QString::fromUtf8("Изменение сеанса #%1").arg(id), this);
    QDateTimeEdit* when = nullptr;
    const QComboBox* engineer = nullptr;
    if (clicked == move) {
        when = new QDateTimeEdit(QDateTime(Format::toQDate(session->start()), QTime(session->start().minuteOfDay() / 60, session->start().minuteOfDay() % 60)), &dlg);
        when->setCalendarPopup(true);
        when->setDisplayFormat(QStringLiteral("dd.MM.yyyy HH:mm"));
        dlg.addWidget(QString::fromUtf8("Новое время"), when);
    }
    if (clicked == reassign) {
        std::vector<std::pair<QString, QVariant>> list;
        for (const SoundEngineer& e : context_.studio().queries().engineers()) list.emplace_back(Format::qs(e.getName()), e.getId());
        engineer = dlg.addCombo(QString::fromUtf8("Звукорежиссёр"), list, session->engineerId());
    }
    const auto* reason = dlg.addText(QString::fromUtf8("Причина"));
    dlg.setApplier([this, reason, clicked, move, reassign, when, engineer, id]() {
        const std::string why = Format::std8(reason->text());
        const DateTime now = context_.now();
        if (clicked == move) {
            const QDateTime v = when->dateTime();
            context_.admin().rescheduleSession(id, DateTime(v.date().year(), v.date().month(), v.date().day(), v.time().hour(), v.time().minute()), why, now);
        }
        else if (clicked == reassign) {
            context_.admin().reassignSession(id, engineer->currentData().toInt(), why, now);
        }
        else {
            context_.admin().cancelSession(id, why, now);
        }
    });
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit dataChanged();
    }
}

void WeekScheduleGrid::drawFreeSlots(QPainter& painter, qreal gridLeft, qreal gridTop, qreal colWidth, const QColor& successCol) {
    QColor freeFill = successCol;
    freeFill.setAlpha(themeManager_.mode() == ThemeMode::Dark ? 55 : 42);
    QPen freePen(successCol, 1.5, Qt::DashLine);

    const auto durMins = static_cast<int>(std::llround(freeHours_ * 60.0));
    for (auto& fs : freeSlots_) {
        const auto dIdx = static_cast<int>(weekStart_.daysTo(fs.day));
        if (dIdx < 0 || dIdx >= 7) continue;
        const qreal x0 = gridLeft + dIdx * colWidth + 3.0;
        const qreal w = std::max(20.0, colWidth - 6.0);
        const qreal y0 = gridTop + ((fs.startMinutes - kStartMinutes) / static_cast<qreal>(kStepMinutes)) * kSlotHeight + 1.0;
        const qreal h = std::max(14.0, (durMins / static_cast<qreal>(kStepMinutes)) * kSlotHeight - 2.0);
        QRectF r(x0, y0, w, h);
        fs.rect = r;

        painter.setPen(freePen);
        painter.setBrush(freeFill);
        painter.drawRoundedRect(r, 6.0, 6.0);

        painter.setPen(successCol);
        QFont sf = font();
        sf.setPointSize(8);
        sf.setBold(true);
        painter.setFont(sf);
        painter.drawText(r.adjusted(4.0, 2.0, -4.0, -2.0), Qt::AlignTop | Qt::AlignLeft,
            QString::fromUtf8("Свободно"));
    }
}

void WeekScheduleGrid::drawSessionBlocks(QPainter& painter, qreal gridLeft, qreal gridTop, qreal colWidth, const QColor& onAccentCol) {
    const auto rooms = visibleRoomIds(visibleSessions_);
    const qreal laneWidth = colWidth / std::max(1, static_cast<int>(rooms.size()));
    const Studio& st = context_.studio();
    QFont blockTitleFont = font();
    blockTitleFont.setPointSize(8);
    blockTitleFont.setBold(true);

    QFont blockSubFont = font();
    blockSubFont.setPointSize(8);

    for (const Session* s : visibleSessions_) {
        const QDate sDate(s->start().year(), s->start().month(), s->start().day());
        const auto dIdx = static_cast<int>(weekStart_.daysTo(sDate));
        if (dIdx < 0 || dIdx >= 7) continue;

        const int startM = s->start().minuteOfDay();
        const int endM = startM + static_cast<int>(std::llround(s->durationHours() * 60.0));
        const int clampedStart = std::max(startM, kStartMinutes);
        const int clampedEnd = std::min(endM, kEndMinutes);
        if (clampedEnd <= clampedStart) continue;

        const auto lane = std::ranges::lower_bound(rooms, s->roomId()) - rooms.begin();
        const qreal x0 = gridLeft + dIdx * colWidth + static_cast<qreal>(lane) * laneWidth + 3.0;
        const qreal w = laneWidth - 6.0;
        const qreal y0 = gridTop + ((clampedStart - kStartMinutes) / static_cast<qreal>(kStepMinutes)) * kSlotHeight + 1.0;
        const qreal h = std::max(18.0, ((clampedEnd - clampedStart) / static_cast<qreal>(kStepMinutes)) * kSlotHeight - 2.0);

        QRectF r(x0, y0, w, h);
        blocks_.emplace_back(s, r);

        QColor fill = sessionFillColor(*s);
        fill.setAlpha(225);

        painter.setPen(QPen(fill.darker(125), 1.0));
        painter.setBrush(fill);
        painter.drawRoundedRect(r, 6.0, 6.0);

        painter.setPen(onAccentCol);
        painter.setFont(blockTitleFont);
        const QString title = QString::fromUtf8("#%1 %2")
            .arg(s->getId())
            .arg(QString::fromUtf8(s->typeName().c_str()));

        const StudioRoom* room = st.queries().rooms().find(s->roomId());
        const QString roomName = room ? QString::fromStdString(room->getName())
            : QString::fromUtf8("Зал #%1").arg(s->roomId());
        const int startMinute = s->start().minuteOfDay();
        const QString startText = QString::fromUtf8("%1:%2")
            .arg(startMinute / 60, 2, 10, QChar('0'))
            .arg(startMinute % 60, 2, 10, QChar('0'));
        const QString sub = QString::fromUtf8("%1 • %2").arg(startText, roomName);

        const QRectF textRect = r.adjusted(6.0, 3.0, -6.0, -3.0);
        const QFontMetrics fmTitle(blockTitleFont);
        painter.drawText(QRectF(textRect.left(), textRect.top(), textRect.width(), fmTitle.height()),
            Qt::AlignLeft | Qt::AlignVCenter, fmTitle.elidedText(title, Qt::ElideRight, static_cast<int>(textRect.width())));

        if (textRect.height() >= fmTitle.height() + 14.0) {
            painter.setFont(blockSubFont);
            const QFontMetrics fmSub(blockSubFont);
            painter.drawText(QRectF(textRect.left(), textRect.top() + fmTitle.height() + 1.0, textRect.width(), fmSub.height()),
                Qt::AlignLeft | Qt::AlignVCenter, fmSub.elidedText(sub, Qt::ElideRight, static_cast<int>(textRect.width())));
        }
    }

}
