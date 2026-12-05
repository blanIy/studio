#include "ServicesPage.h"

#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "EmptyState.h"
#include "PageHeader.h"
#include "Person.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"

ServicesPage::ServicesPage(AppContext& context,
    ThemeManager& themeManager,
    QWidget* parent)
    : QWidget(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(16);

    auto* header = new PageHeader(
        QString::fromUtf8("Услуги и цены"),
        QString::fromUtf8("Базовые почасовые ставки залов и звукорежиссёров"),
        nullptr,
        container);
    mainLayout->addWidget(header);

    contentContainer_ = new QWidget(container);
    contentContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* contentLayout = new QVBoxLayout(contentContainer_);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(16);
    mainLayout->addWidget(contentContainer_);

    roomsTitle_ = new QLabel(QString::fromUtf8("Залы"), contentContainer_);
    roomsTitle_->setProperty("role", QStringLiteral("h2"));
    contentLayout->addWidget(roomsTitle_);

    roomsTable_ = new QTableWidget(contentContainer_);
    roomsTable_->setColumnCount(2);
    roomsTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("Название зала"),
        QString::fromUtf8("Ставка за час")
        });
    roomsTable_->setAlternatingRowColors(true);
    roomsTable_->setShowGrid(false);
    roomsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    roomsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    roomsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    roomsTable_->verticalHeader()->setVisible(false);
    roomsTable_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    roomsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    roomsTable_->horizontalHeader()->setStretchLastSection(true);
    roomsTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    contentLayout->addWidget(roomsTable_);

    engineersTitle_ = new QLabel(QString::fromUtf8("Звукорежиссёры"), contentContainer_);
    engineersTitle_->setProperty("role", QStringLiteral("h2"));
    contentLayout->addWidget(engineersTitle_);

    engineersTable_ = new QTableWidget(contentContainer_);
    engineersTable_->setColumnCount(3);
    engineersTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("Имя"),
        QString::fromUtf8("Специализация"),
        QString::fromUtf8("Ставка за час")
        });
    engineersTable_->setAlternatingRowColors(true);
    engineersTable_->setShowGrid(false);
    engineersTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    engineersTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    engineersTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    engineersTable_->verticalHeader()->setVisible(false);
    engineersTable_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    engineersTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    engineersTable_->horizontalHeader()->setStretchLastSection(true);
    engineersTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    contentLayout->addWidget(engineersTable_);

    noteCard_ = new QFrame(contentContainer_);
    noteCard_->setObjectName(QStringLiteral("CardFrame"));
    noteCard_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* noteLayout = new QVBoxLayout(noteCard_);
    noteLayout->setContentsMargins(16, 14, 16, 14);
    noteLayout->setSpacing(4);

    auto* noteLbl = new QLabel(
        QString::fromUtf8(branding::kPricingDisclaimer.data(),
            static_cast<int>(branding::kPricingDisclaimer.size())),
        noteCard_);
    noteLbl->setProperty("role", QStringLiteral("caption"));
    noteLbl->setWordWrap(true);
    noteLayout->addWidget(noteLbl);
    contentLayout->addWidget(noteCard_);

    emptyState_ = new EmptyState(
        QStringLiteral("sliders"),
        QString::fromUtf8("Информация появится позже"),
        QString::fromUtf8("Данные о залах и звукорежиссёрах ещё не добавлены."),
        themeManager_,
        container);
    mainLayout->addWidget(emptyState_, 1);

    mainLayout->addStretch(1);

    refresh();
}

void ServicesPage::refresh() {
    const Studio& st = context_.studio();
    const auto& roomsRepo = st.rooms();
    const auto& engineersRepo = st.engineers();

    if (roomsRepo.empty() && engineersRepo.empty()) {
        contentContainer_->hide();
        emptyState_->show();
        return;
    }

    emptyState_->hide();
    contentContainer_->show();

    roomsTable_->setRowCount(static_cast<int>(roomsRepo.size()));
    int rRow = 0;
    for (const StudioRoom& room : roomsRepo) {
        roomsTable_->setItem(rRow, 0, new QTableWidgetItem(QString::fromStdString(room.getName())));
        roomsTable_->setItem(rRow, 1, new QTableWidgetItem(QString::number(room.getBaseRatePerHour(), 'f', 2)));
        ++rRow;
    }
    roomsTable_->setVisible(!roomsRepo.empty());
    roomsTitle_->setVisible(!roomsRepo.empty());

    engineersTable_->setRowCount(static_cast<int>(engineersRepo.size()));
    int eRow = 0;
    for (const SoundEngineer& eng : engineersRepo) {
        engineersTable_->setItem(eRow, 0, new QTableWidgetItem(QString::fromStdString(eng.getName())));
        engineersTable_->setItem(eRow, 1, new QTableWidgetItem(QString::fromStdString(eng.getSpecialization())));
        engineersTable_->setItem(eRow, 2, new QTableWidgetItem(QString::number(eng.hourlyCost(), 'f', 2)));
        ++eRow;
    }
    engineersTable_->setVisible(!engineersRepo.empty());
    engineersTitle_->setVisible(!engineersRepo.empty());
}