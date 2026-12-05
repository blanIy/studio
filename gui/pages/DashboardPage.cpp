#include "DashboardPage.h"

#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTableWidget>
#include <QVBoxLayout>
#include <vector>

#include "AppContext.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "User.h"

DashboardPage::DashboardPage(AppContext& context, QWidget* parent)
    : QWidget(parent), context_(context) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(16);

    greetingLabel_ = new QLabel(container);
    greetingLabel_->setObjectName(QStringLiteral("TitleLabel"));
    mainLayout->addWidget(greetingLabel_);

    roleHintLabel_ = new QLabel(container);
    roleHintLabel_->setObjectName(QStringLiteral("SubtitleLabel"));
    mainLayout->addWidget(roleHintLabel_);

    cardsLayout_ = new QGridLayout();
    cardsLayout_->setSpacing(12);
    mainLayout->addLayout(cardsLayout_);

    tableTitleLabel_ = new QLabel(QString::fromUtf8("Ближайшие сессии"), container);
    tableTitleLabel_->setObjectName(QStringLiteral("TitleLabel"));
    mainLayout->addWidget(tableTitleLabel_);

    sessionsTable_ = new QTableWidget(container);
    sessionsTable_->setColumnCount(5);
    sessionsTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("ID"),
        QString::fromUtf8("Тип"),
        QString::fromUtf8("Начало"),
        QString::fromUtf8("Длительность, ч"),
        QString::fromUtf8("Зал / статус")
        });
    sessionsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    sessionsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    sessionsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    sessionsTable_->verticalHeader()->setVisible(false);
    sessionsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    sessionsTable_->horizontalHeader()->setStretchLastSection(true);
    sessionsTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    mainLayout->addWidget(sessionsTable_, 1);

    emptyLabel_ = new QLabel(QString::fromUtf8("Ближайших сессий нет."), container);
    emptyLabel_->setObjectName(QStringLiteral("SubtitleLabel"));
    mainLayout->addWidget(emptyLabel_);
}

void DashboardPage::clearCards() {
    while (QLayoutItem* item = cardsLayout_->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }
}

void DashboardPage::addMetricCard(int row, int col, const QString& caption, const QString& value) {
    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(6);

    auto* capLabel = new QLabel(caption, card);
    capLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    capLabel->setWordWrap(true);
    layout->addWidget(capLabel);

    auto* valLabel = new QLabel(value, card);
    valLabel->setObjectName(QStringLiteral("TitleLabel"));
    layout->addWidget(valLabel);

    cardsLayout_->addWidget(card, row, col);
}

void DashboardPage::refresh() {
    clearCards();

    const User* user = context_.auth().currentUser();
    if (!user) return;

    const Studio& st = context_.studio();
    const Role role = user->getRole();

    greetingLabel_->setText(QString::fromUtf8("Добро пожаловать, %1").arg(context_.currentUserDisplayName()));
    roleHintLabel_->setText(QString::fromUtf8("Роль: %1 | Логин: %2")
        .arg(QString::fromUtf8(roleLabel(role).c_str()))
        .arg(QString::fromStdString(user->getLogin())));

    if (role == Role::ADMIN) {
        const StudioStats stats = st.statistics();
        addMetricCard(0, 0, QString::fromUtf8("Клиенты"), QString::number(stats.clients));
        addMetricCard(0, 1, QString::fromUtf8("Звукорежиссёры"), QString::number(stats.engineers));
        addMetricCard(0, 2, QString::fromUtf8("Проекты"), QString::number(stats.projects));
        addMetricCard(1, 0, QString::fromUtf8("Сессии всего"), QString::number(stats.sessionsTotal));
        addMetricCard(1, 1, QString::fromUtf8("Неоплаченные счета"), QString::number(stats.invoicesUnpaid));

        tableTitleLabel_->hide();
        sessionsTable_->hide();
        emptyLabel_->hide();
        return;
    }

    const int personId = user->getLinkedPersonId();
    const DateTime nowDt = context_.now();

    std::size_t ownProjectsCount = 0;
    std::vector<const Session*> allUpcoming;

    if (role == Role::CLIENT) {
        ownProjectsCount = st.projectsOfClient(personId).size();
        allUpcoming = st.upcomingSessionsOfClient(personId, nowDt, 0);
    }
    else if (role == Role::ENGINEER) {
        ownProjectsCount = st.projectsOfEngineer(personId).size();
        allUpcoming = st.upcomingSessionsOfEngineer(personId, nowDt, 0);
    }

    addMetricCard(0, 0, QString::fromUtf8("Мои проекты"), QString::number(ownProjectsCount));
    addMetricCard(0, 1, QString::fromUtf8("Ближайших сессий"), QString::number(allUpcoming.size()));

    tableTitleLabel_->show();
    if (allUpcoming.empty()) {
        tableTitleLabel_->setText(QString::fromUtf8("Ближайшие сессии"));
        sessionsTable_->hide();
        emptyLabel_->show();
    }
    else {
        emptyLabel_->hide();
        sessionsTable_->show();

        const std::size_t shownCount = allUpcoming.size() > 5 ? 5 : allUpcoming.size();
        tableTitleLabel_->setText(allUpcoming.size() > 5
            ? QString::fromUtf8("Ближайшие сессии (показаны первые 5)")
            : QString::fromUtf8("Ближайшие сессии"));

        sessionsTable_->setRowCount(static_cast<int>(shownCount));
        for (int row = 0; row < static_cast<int>(shownCount); ++row) {
            const Session* s = allUpcoming[static_cast<std::size_t>(row)];
            const StudioRoom* room = st.rooms().find(s->roomId());
            const QString roomName = room ? QString::fromStdString(room->getName())
                : QString::fromUtf8("Зал #%1").arg(s->roomId());
            const QString roomAndStatus = QString::fromUtf8("%1 (%2)")
                .arg(roomName)
                .arg(QString::fromUtf8(statusLabel(s->status()).c_str()));

            sessionsTable_->setItem(row, 0, new QTableWidgetItem(QString::number(s->getId())));
            sessionsTable_->setItem(row, 1, new QTableWidgetItem(QString::fromUtf8(s->typeName().c_str())));
            sessionsTable_->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(s->start().toString())));
            sessionsTable_->setItem(row, 3, new QTableWidgetItem(QString::number(s->durationHours(), 'f', 1)));
            sessionsTable_->setItem(row, 4, new QTableWidgetItem(roomAndStatus));
        }
    }
}