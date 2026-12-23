#include "DashboardPage.h"

#include <cstdio>
#include <memory>
#include <algorithm>

#include <QColor>
#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "AppContext.h"
#include "UiKit.h"
#include "Format.h"
#include "EmptyState.h"
#include "ImagePanel.h"
#include "MetricCard.h"
#include "Person.h"
#include "PortfolioSection.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"
#include "User.h"

DashboardPage::DashboardPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    const auto page = ui::scrollPage(this);
    auto* container = page.container;
    auto* mainLayout = page.layout;

    heroBanner_ = new ImagePanel(QStringLiteral("dashboard_banner.jpg"), themeManager_, container);
    heroBanner_->setObjectName(QStringLiteral("HeroCard"));
    heroBanner_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);

    auto* heroLayout = new QVBoxLayout(heroBanner_);
    heroLayout->setContentsMargins(24, 20, 24, 20);
    heroLayout->setSpacing(6);

    greetingLabel_ = new QLabel(heroBanner_);
    greetingLabel_->setProperty("role", QStringLiteral("h1"));
    greetingLabel_->setWordWrap(true);
    heroLayout->addWidget(greetingLabel_);

    roleMetaLabel_ = new QLabel(heroBanner_);
    roleMetaLabel_->setProperty("role", QStringLiteral("caption"));
    roleMetaLabel_->setWordWrap(true);
    heroLayout->addWidget(roleMetaLabel_);

    mainLayout->addWidget(heroBanner_);

    auto cardsLayoutOwner = std::make_unique<QGridLayout>();
    cardsLayout_ = cardsLayoutOwner.get();
    cardsLayout_->setSpacing(12);
    mainLayout->addLayout(cardsLayoutOwner.release());

    tableTitleLabel_ = new QLabel(QString::fromUtf8("Ближайшие сессии"), container);
    tableTitleLabel_->setProperty("role", QStringLiteral("h2"));
    mainLayout->addWidget(tableTitleLabel_);

    sessionsTable_ = new QTableWidget(container);
    sessionsTable_->setColumnCount(7);
    sessionsTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("ID"),
        QString::fromUtf8("Тип"),
        QString::fromUtf8("Начало"),
        QString::fromUtf8("Длительность, ч"),
        QString::fromUtf8("Клиент"),
        QString::fromUtf8("Инженер"),
        QString::fromUtf8("Статус")
        });
    sessionsTable_->setAlternatingRowColors(true);
    sessionsTable_->setShowGrid(false);
    sessionsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    sessionsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    sessionsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    sessionsTable_->verticalHeader()->setVisible(false);
    sessionsTable_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    sessionsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    sessionsTable_->horizontalHeader()->setStretchLastSection(true);
    sessionsTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    mainLayout->addWidget(sessionsTable_, 1);

    emptyState_ = new EmptyState(
        QStringLiteral("calendar"),
        QString::fromUtf8("Ближайших сессий нет"),
        QString::fromUtf8("Запланированные или подтверждённые сессии появятся здесь."),
        themeManager_,
        container);
    mainLayout->addWidget(emptyState_, 1);

    mainLayout->addWidget(new PortfolioSection(container));

    mainLayout->addStretch(1);

    connect(&themeManager_, &ThemeManager::themeChanged, this, &DashboardPage::refreshTableTheme);
}

void DashboardPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutCards();
}

void DashboardPage::clearCards() {
    ui::clearCards(cardsLayout_, metricCards_);
}

void DashboardPage::relayoutCards() {
    if (metricCards_.empty()) {
        return;
    }
    while (std::unique_ptr<QLayoutItem> item{cardsLayout_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }
    const int cols = (width() >= 900) ? 3 : 2;
    for (std::size_t i = 0; i < metricCards_.size(); ++i) {
        const auto idx = static_cast<int>(i);
        cardsLayout_->addWidget(metricCards_[i], idx / cols, idx % cols);
    }
}

QColor DashboardPage::statusColorFor(const QString& statusKey) const {
    if (statusKey == QStringLiteral("CONFIRMED")) {
        return themeManager_.color(QStringLiteral("success"));
    }
    if (statusKey == QStringLiteral("PLANNED")) {
        return themeManager_.color(QStringLiteral("warning"));
    }
    if (statusKey == QStringLiteral("CANCELLED")) {
        return themeManager_.color(QStringLiteral("danger"));
    }
    return themeManager_.color(QStringLiteral("info"));
}

void DashboardPage::refreshTableTheme() const {
    if (!sessionsTable_ || !sessionsTable_->isVisible()) {
        return;
    }
    for (int row = 0; row < sessionsTable_->rowCount(); ++row) {
        QTableWidgetItem* statusItem = sessionsTable_->item(row, 6);
        if (!statusItem) {
            continue;
        }
        const QString code = statusItem->data(Qt::UserRole).toString();
        statusItem->setForeground(QBrush(statusColorFor(code)));
    }
}

void DashboardPage::populateSessionsTable(const std::vector<const Session*>& shownSessions) {
    const Studio& st = context_.studio();
    sessionsTable_->setRowCount(static_cast<int>(shownSessions.size()));

    for (int row = 0; row < static_cast<int>(shownSessions.size()); ++row) {
        const Session* s = shownSessions[static_cast<std::size_t>(row)];

        const Client* client = st.queries().clients().find(s->clientId());
        const QString clientName = client ? QString::fromStdString(client->getName())
            : QString::fromUtf8("Клиент #%1").arg(s->clientId());

        const SoundEngineer* eng = st.queries().engineers().find(s->engineerId());
        const QString engName = eng ? QString::fromStdString(eng->getName())
            : QString::fromUtf8("Инженер #%1").arg(s->engineerId());

        const QString code = QString::fromStdString(toString(s->status()));
        const QString statusText = QString::fromUtf8("● %1").arg(QString::fromUtf8(statusLabel(s->status()).c_str()));

        auto statusItemOwner = std::make_unique<QTableWidgetItem>(statusText);
        auto* statusItem = statusItemOwner.get();
        statusItem->setData(Qt::UserRole, code);
        statusItem->setForeground(QBrush(statusColorFor(code)));

        sessionsTable_->setItem(row, 0, new QTableWidgetItem(QString::number(s->getId())));
        sessionsTable_->setItem(row, 1, new QTableWidgetItem(QString::fromUtf8(s->typeName().c_str())));
        sessionsTable_->setItem(row, 2, new QTableWidgetItem(Format::dateTime(s->start())));
        sessionsTable_->setItem(row, 3, new QTableWidgetItem(QString::number(s->durationHours(), 'f', 1)));
        sessionsTable_->setItem(row, 4, new QTableWidgetItem(clientName));
        sessionsTable_->setItem(row, 5, new QTableWidgetItem(engName));
        sessionsTable_->setItem(row, 6, statusItemOwner.release());
    }
}

void DashboardPage::refresh() {
    clearCards();

    const User* user = context_.auth().currentUser();
    if (!user) {
        return;
    }

    const Role role = user->getRole();
    const DateTime nowDt = context_.now();
    const QDateTime qNow = AppContext::toQDateTime(nowDt);
    const QLocale ruLocale(QLocale::Russian);
    const QString formattedDate = ruLocale.toString(qNow.date(), QStringLiteral("dddd, d MMMM yyyy"));

    greetingLabel_->setText(QString::fromUtf8("Добро пожаловать, %1").arg(context_.currentUserDisplayName()));
    roleMetaLabel_->setText(QString::fromUtf8("%1 • %2").arg(QString::fromUtf8(roleLabel(role).c_str()), formattedDate));

    const int personId = user->getLinkedPersonId();
    std::size_t unread = 0;
    try {
        unread = context_.notifications().unreadCount();
    }
    catch (const StudioException&) {
        std::fputs("gui/pages/DashboardPage.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
    }

    std::vector<const Session*> upcoming;
    if (role == Role::ADMIN) upcoming = adminCards(nowDt, unread);
    else if (role == Role::CLIENT) upcoming = clientCards(personId, nowDt, unread);
    else upcoming = engineerCards(personId, nowDt, unread);
    relayoutCards();

    tableTitleLabel_->show();
    if (upcoming.empty()) {
        tableTitleLabel_->setText(QString::fromUtf8("Ближайшие сессии"));
        sessionsTable_->hide();
        emptyState_->show();
        return;
    }
    emptyState_->hide();
    sessionsTable_->show();
    const std::size_t shownCount = upcoming.size() > 5 ? 5 : upcoming.size();
    tableTitleLabel_->setText(upcoming.size() > 5 ? QString::fromUtf8("Ближайшие сессии (показаны первые 5)") : QString::fromUtf8("Ближайшие сессии"));
    std::vector<const Session*> shown(upcoming.begin(), upcoming.begin() + static_cast<std::ptrdiff_t>(shownCount));
    populateSessionsTable(shown);
}

bool DashboardPage::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonRelease && watched != nullptr && !watched->property("navigateKey").toString().isEmpty()) {
        emit navigateRequested(watched->property("navigateKey").toString());
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void DashboardPage::addMetricCard(const QString& icon, const QString& caption, const QString& value, const QString& token, const QString& navigateKey) {
    auto* card = new MetricCard(icon, caption, value, themeManager_, token, this);
    if (!navigateKey.isEmpty()) {
        card->setCursor(Qt::PointingHandCursor);
        card->installEventFilter(this);
        card->setProperty("navigateKey", navigateKey);
    }
    metricCards_.push_back(card);
}

std::vector<const Session*> DashboardPage::adminCards(const DateTime& nowDt, std::size_t unread) {
    const Studio& st = context_.studio();
    const auto accent = QStringLiteral("accent");
    const auto warning = QStringLiteral("warning");
    const QString unreadToken = unread > 0 ? warning : accent;
    std::vector<const Session*> upcoming;
    for (const auto& s : st.queries().sessions())
        if (s->status() != SessionStatus::CANCELLED && s->start() > nowDt) upcoming.push_back(s.get());
    std::ranges::sort(upcoming, [](const Session* a, const Session* b) { return a->start() < b->start(); });

    const StudioStats stats = st.queries().statistics();
    double monthRevenue = 0.0;
    try {
        const DateTime from(nowDt.year(), nowDt.month(), 1, 0, 0);
        monthRevenue = context_.reports().revenue(from, nowDt).net;
    }
    catch (const StudioException&) {
        std::fputs("gui/pages/DashboardPage.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
    }
    const std::size_t queue = context_.orders().queue().size();
    const std::size_t offers = context_.failures().openOffers().size();
    addMetricCard(QStringLiteral("wallet"), QString::fromUtf8("Выручка за месяц"), Format::money(monthRevenue), accent, QStringLiteral("reports"));
    addMetricCard(QStringLiteral("clipboard"), QString::fromUtf8("Очередь заказов"), QString::number(queue), queue > 0 ? warning : accent, QStringLiteral("orders"));
    addMetricCard(QStringLiteral("calendar"), QString::fromUtf8("Сеансов впереди"), QString::number(upcoming.size()), accent, QStringLiteral("calendar"));
    addMetricCard(QStringLiteral("alert"), QString::fromUtf8("Ждут ответа клиента"), QString::number(offers), offers > 0 ? warning : accent, QString());
    addMetricCard(QStringLiteral("users"), QString::fromUtf8("Клиенты"), QString::number(stats.clients), accent, QStringLiteral("staff"));
    addMetricCard(QStringLiteral("bell"), QString::fromUtf8("Новые уведомления"), QString::number(unread), unreadToken, QStringLiteral("notifications"));
    return upcoming;
}

std::vector<const Session*> DashboardPage::clientCards(int personId, const DateTime& nowDt, std::size_t unread) {
    const Studio& st = context_.studio();
    const auto accent = QStringLiteral("accent");
    const auto warning = QStringLiteral("warning");
    const QString unreadToken = unread > 0 ? warning : accent;
    std::vector<const Session*> upcoming;
    upcoming = st.queries().upcomingSessionsOfClient(personId, nowDt, 0);
    const std::size_t unpaid = context_.checkout().unpaidItems().size();
    const Client* c = st.queries().clients().find(personId);
    addMetricCard(QStringLiteral("calendar"), QString::fromUtf8("Ближайшие записи"), QString::number(upcoming.size()), accent, QStringLiteral("bookings"));
    addMetricCard(QStringLiteral("bag"), QString::fromUtf8("Ждут оплаты"), QString::number(unpaid), unpaid > 0 ? warning : accent, QStringLiteral("purchases"));
    addMetricCard(QStringLiteral("folder"), QString::fromUtf8("Мои проекты"), QString::number(st.queries().projectsOfClient(personId).size()), accent, QStringLiteral("projects"));
    addMetricCard(QStringLiteral("bell"), QString::fromUtf8("Новые уведомления"), QString::number(unread), unreadToken, QStringLiteral("notifications"));
    if (c != nullptr && c->getDiscountPercent() > 0.0)
        addMetricCard(QStringLiteral("dollar"), QString::fromUtf8("Ваша скидка"), Format::percent(c->getDiscountPercent()), accent, QString());
    return upcoming;
}

std::vector<const Session*> DashboardPage::engineerCards(int personId, const DateTime& nowDt, std::size_t unread) {
    const Studio& st = context_.studio();
    const auto accent = QStringLiteral("accent");
    const auto warning = QStringLiteral("warning");
    const QString unreadToken = unread > 0 ? warning : accent;
    std::vector<const Session*> upcoming;
    upcoming = st.queries().upcomingSessionsOfEngineer(personId, nowDt, 0);
    std::size_t active = 0;
    for (const OrderItem* item : context_.orders().myTasks())
        if (item->status() != OrderItemStatus::DONE) ++active;
    addMetricCard(QStringLiteral("calendar"), QString::fromUtf8("Ближайшие сеансы"), QString::number(upcoming.size()), accent, QStringLiteral("calendar"));
    addMetricCard(QStringLiteral("clipboard"), QString::fromUtf8("Задания в работе"), QString::number(active), active > 0 ? warning : accent, QStringLiteral("tasks"));
    addMetricCard(QStringLiteral("folder"), QString::fromUtf8("Мои проекты"), QString::number(st.queries().projectsOfEngineer(personId).size()), accent, QStringLiteral("projects"));
    addMetricCard(QStringLiteral("bell"), QString::fromUtf8("Новые уведомления"), QString::number(unread), unreadToken, QStringLiteral("notifications"));
    return upcoming;
}
