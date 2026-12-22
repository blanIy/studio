#include "RoomsPage.h"

#include <memory>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "ImagePanel.h"
#include "EmptyState.h"
#include "Equipment.h"
#include "PageHeader.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"

RoomsPage::RoomsPage(AppContext& context,
    ThemeManager& themeManager,
    QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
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
        QString::fromUtf8("Залы и оборудование"),
        QString::fromUtf8("Акустические залы, установленное оборудование и позиции для аренды"),
        nullptr,
        container);
    mainLayout->addWidget(header);

    contentContainer_ = new QWidget(container);
    contentContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* contentLayout = new QVBoxLayout(contentContainer_);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(16);
    mainLayout->addWidget(contentContainer_);

    auto roomsGridOwner = std::make_unique<QGridLayout>();
    roomsGrid_ = roomsGridOwner.get();
    roomsGrid_->setSpacing(12);
    contentLayout->addLayout(roomsGridOwner.release());

    rentalTitle_ = new QLabel(QString::fromUtf8("Оборудование для аренды"), contentContainer_);
    rentalTitle_->setProperty("role", QStringLiteral("h2"));
    contentLayout->addWidget(rentalTitle_);

    rentalTable_ = new QTableWidget(contentContainer_);
    rentalTable_->setColumnCount(2);
    rentalTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("Модель"),
        QString::fromUtf8("Цена аренды")
        });
    rentalTable_->setAlternatingRowColors(true);
    rentalTable_->setShowGrid(false);
    rentalTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rentalTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    rentalTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    rentalTable_->verticalHeader()->setVisible(false);
    rentalTable_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    rentalTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    rentalTable_->horizontalHeader()->setStretchLastSection(true);
    rentalTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    contentLayout->addWidget(rentalTable_);

    emptyState_ = new EmptyState(
        QStringLiteral("sliders"),
        QString::fromUtf8("Информация появится позже"),
        QString::fromUtf8("Список залов и оборудования пока пуст."),
        themeManager_,
        container);
    mainLayout->addWidget(emptyState_, 1);

    mainLayout->addStretch(1);

    RoomsPage::refresh();
}

void RoomsPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutRoomCards();
}

void RoomsPage::clearRoomCards() {
    while (std::unique_ptr<QLayoutItem> item{roomsGrid_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }
    for (QWidget* card : roomCards_) {
        card->hide();
        card->deleteLater();
    }
    roomCards_.clear();
}

void RoomsPage::relayoutRoomCards() {
    if (roomCards_.empty()) {
        return;
    }
    while (std::unique_ptr<QLayoutItem> item{roomsGrid_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }

    int cols = 1;
    if (width() >= 900) {
        cols = 3;
    }
    else if (width() >= 560) {
        cols = 2;
    }

    for (std::size_t i = 0; i < roomCards_.size(); ++i) {
        const auto idx = static_cast<int>(i);
        roomsGrid_->addWidget(roomCards_[i], idx / cols, idx % cols);
    }
}

void RoomsPage::refresh() {
    clearRoomCards();

    const Studio& st = context_.studio();
    const auto& roomsRepo = st.rooms();
    const auto& eqRepo = st.equipment();

    std::vector<const Equipment*> rentalItems;
    for (const Equipment& eq : eqRepo) {
        if (eq.getRentalFee() > 0.0) {
            rentalItems.push_back(&eq);
        }
    }

    if (roomsRepo.empty() && rentalItems.empty()) {
        contentContainer_->hide();
        emptyState_->show();
        return;
    }

    emptyState_->hide();
    contentContainer_->show();

    QWidget* parentBox = contentContainer_;
    for (const StudioRoom& room : roomsRepo) {
        auto* card = new QFrame(parentBox);
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 16, 16, 16);
        cardLayout->setSpacing(6);

        auto* photo = new ImagePanel(QStringLiteral("rooms/room_%1.jpg").arg(room.getId()), themeManager_, card);
        photo->setAspectRatio(16.0 / 9.0);
        photo->setMaximumHeight(170);
        cardLayout->addWidget(photo);

        auto* nameLbl = new QLabel(QString::fromStdString(room.getName()), card);
        nameLbl->setProperty("role", QStringLiteral("h2"));
        nameLbl->setWordWrap(true);
        cardLayout->addWidget(nameLbl);

        auto* rateLbl = new QLabel(
            QString::fromUtf8("Запись: %1 в час").arg(Format::money(room.getRecordingRatePerHour())),
            card);
        rateLbl->setProperty("role", QStringLiteral("caption"));
        cardLayout->addWidget(rateLbl);

        if (const auto& eqIds = room.equipmentIds(); eqIds.empty()) {
            auto* noneLbl = new QLabel(QString::fromUtf8("• Оборудование не закреплено"), card);
            noneLbl->setProperty("role", QStringLiteral("caption"));
            noneLbl->setWordWrap(true);
            cardLayout->addWidget(noneLbl);
        }
        else {
            for (int eqId : eqIds) {
                const Equipment* eq = eqRepo.find(eqId);
                if (!eq) {
                    continue;
                }
                const QString condText = eq->isWorking()
                    ? QString::fromUtf8("исправно")
                    : QString::fromUtf8("на ремонте");
                auto* eqLbl = new QLabel(
                    QString::fromUtf8("• %1 (%2)")
                    .arg(QString::fromStdString(eq->getModel()), condText),
                    card);
                eqLbl->setProperty("role", QStringLiteral("caption"));
                eqLbl->setWordWrap(true);
                cardLayout->addWidget(eqLbl);
            }
        }

        roomCards_.push_back(card);
    }

    relayoutRoomCards();

    rentalTitle_->setVisible(!rentalItems.empty());
    rentalTable_->setVisible(!rentalItems.empty());
    rentalTable_->setRowCount(static_cast<int>(rentalItems.size()));
    for (int i = 0; i < static_cast<int>(rentalItems.size()); ++i) {
        const Equipment* eq = rentalItems[static_cast<std::size_t>(i)];
        rentalTable_->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(eq->getModel())));
        rentalTable_->setItem(i, 1, new QTableWidgetItem(QString::number(eq->getRentalFee(), 'f', 2)));
    }
}