#include "ServicesPage.h"

#include <memory>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "EmptyState.h"
#include "Exceptions.h"
#include "PageHeader.h"
#include "Person.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"
#include "Utils.h"

namespace {

    QString calcParamLabelForType(SessionType t) {
        switch (t) {
            using enum SessionType;
        case RECORDING:
            return QString::fromUtf8("Треков:");
        case MIXING:
            return QString::fromUtf8("Стемов:");
        case MASTERING:
            return QString::fromUtf8("Формат выдачи:");
        case REHEARSAL:
        default:
            return QString::fromUtf8("Музыкантов:");
        }
    }

}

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

    calcCard_ = new QFrame(contentContainer_);
    calcCard_->setObjectName(QStringLiteral("CardFrame"));
    calcCard_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* calcLayout = new QVBoxLayout(calcCard_);
    calcLayout->setContentsMargins(18, 16, 18, 16);
    calcLayout->setSpacing(10);

    auto* calcTitle = new QLabel(QString::fromUtf8("Калькулятор стоимости"), calcCard_);
    calcTitle->setProperty("role", QStringLiteral("h2"));
    calcLayout->addWidget(calcTitle);

    auto calcFormOwner = std::make_unique<QFormLayout>();
    auto* calcForm = calcFormOwner.get();
    calcForm->setSpacing(8);
    calcForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    calcLayout->addLayout(calcFormOwner.release());

    calcTypeCombo_ = new QComboBox(calcCard_);
    calcTypeCombo_->addItem(QString::fromUtf8("Запись (K = 1.00)"), static_cast<int>(SessionType::RECORDING));
    calcTypeCombo_->addItem(QString::fromUtf8("Сведение (K = 1.15)"), static_cast<int>(SessionType::MIXING));
    calcTypeCombo_->addItem(QString::fromUtf8("Мастеринг (K = 1.30)"), static_cast<int>(SessionType::MASTERING));
    calcTypeCombo_->addItem(QString::fromUtf8("Репетиция (K = 0.85)"), static_cast<int>(SessionType::REHEARSAL));
    calcForm->addRow(QString::fromUtf8("Тип сессии:"), calcTypeCombo_);

    calcRoomCombo_ = new QComboBox(calcCard_);
    calcForm->addRow(QString::fromUtf8("Зал:"), calcRoomCombo_);

    calcEngineerCombo_ = new QComboBox(calcCard_);
    calcForm->addRow(QString::fromUtf8("Звукорежиссёр:"), calcEngineerCombo_);

    calcHoursSpin_ = new QDoubleSpinBox(calcCard_);
    calcHoursSpin_->setRange(Session::kMinHours, Session::kMaxHours);
    calcHoursSpin_->setSingleStep(0.5);
    calcHoursSpin_->setDecimals(1);
    calcHoursSpin_->setValue(2.0);
    calcForm->addRow(QString::fromUtf8("Часы:"), calcHoursSpin_);

    calcParamLabel_ = new QLabel(calcParamLabelForType(SessionType::RECORDING), calcCard_);
    calcParamSpin_ = new QSpinBox(calcCard_);
    calcParamSpin_->setRange(1, 200);
    calcParamSpin_->setValue(4);
    calcForm->addRow(calcParamLabel_, calcParamSpin_);

    calcResultLabel_ = new QLabel(calcCard_);
    calcResultLabel_->setProperty("role", QStringLiteral("h2"));
    calcLayout->addWidget(calcResultLabel_);

    calcSubLabel_ = new QLabel(
        QString::fromUtf8("Базовый расчёт без скидки клиента, аренды оборудования и продюсера."),
        calcCard_);
    calcSubLabel_->setProperty("role", QStringLiteral("caption"));
    calcSubLabel_->setWordWrap(true);
    calcLayout->addWidget(calcSubLabel_);

    contentLayout->addWidget(calcCard_);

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

    connect(calcTypeCombo_, &QComboBox::currentIndexChanged, this, &ServicesPage::recalculateCalculator);
    connect(calcRoomCombo_, &QComboBox::currentIndexChanged, this, &ServicesPage::recalculateCalculator);
    connect(calcEngineerCombo_, &QComboBox::currentIndexChanged, this, &ServicesPage::recalculateCalculator);
    connect(calcHoursSpin_, &QDoubleSpinBox::valueChanged, this, &ServicesPage::recalculateCalculator);
    connect(calcParamSpin_, &QSpinBox::valueChanged, this, &ServicesPage::recalculateCalculator);

    refresh();
}

void ServicesPage::populateCalculatorSelectors() {
    const int prevRoom = calcRoomCombo_->currentData().isValid() ? calcRoomCombo_->currentData().toInt() : 0;
    const int prevEng = calcEngineerCombo_->currentData().isValid() ? calcEngineerCombo_->currentData().toInt() : 0;

    calcRoomCombo_->blockSignals(true);
    calcRoomCombo_->clear();
    for (const StudioRoom& r : context_.studio().rooms()) {
        calcRoomCombo_->addItem(QString::fromStdString(r.getName()), r.getId());
    }
    const int rIdx = calcRoomCombo_->findData(prevRoom);
    int roomSelection = rIdx;
    if (roomSelection < 0) roomSelection = calcRoomCombo_->count() > 0 ? 0 : -1;
    calcRoomCombo_->setCurrentIndex(roomSelection);
    calcRoomCombo_->blockSignals(false);

    calcEngineerCombo_->blockSignals(true);
    calcEngineerCombo_->clear();
    for (const SoundEngineer& e : context_.studio().engineers()) {
        calcEngineerCombo_->addItem(QString::fromStdString(e.getName()), e.getId());
    }
    const int eIdx = calcEngineerCombo_->findData(prevEng);
    int engineerSelection = eIdx;
    if (engineerSelection < 0) engineerSelection = calcEngineerCombo_->count() > 0 ? 0 : -1;
    calcEngineerCombo_->setCurrentIndex(engineerSelection);
    calcEngineerCombo_->blockSignals(false);
}

void ServicesPage::recalculateCalculator() {
    const auto t = static_cast<SessionType>(calcTypeCombo_->currentData().toInt());
    calcParamLabel_->setText(calcParamLabelForType(t));

    const int roomId = calcRoomCombo_->currentData().isValid() ? calcRoomCombo_->currentData().toInt() : 0;
    const int engId = calcEngineerCombo_->currentData().isValid() ? calcEngineerCombo_->currentData().toInt() : 0;
    if (roomId == 0 || engId == 0) {
        calcResultLabel_->setText(QString::fromUtf8("Итого: —"));
        calcSubLabel_->setText(QString::fromUtf8("Для расчёта стоимости нужны зал и звукорежиссёр."));
        return;
    }

    try {
        const double cost = context_.studio().estimateCost(
            t,
            calcParamSpin_->value(),
            calcHoursSpin_->value(),
            roomId,
            engId,
            0,
            0,
            {});
        calcResultLabel_->setText(QString::fromUtf8("Итого: %1")
            .arg(QString::fromStdString(util::formatMoney(cost))));
        calcSubLabel_->setText(QString::fromUtf8("Базовый расчёт без скидки клиента, аренды оборудования и продюсера."));
    }
    catch (const StudioException& e) {
        calcResultLabel_->setText(QString::fromUtf8("Итого: —"));
        calcSubLabel_->setText(QString::fromUtf8(e.what()));
    }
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
        roomsTable_->setItem(rRow, 1, new QTableWidgetItem(QString::number(room.getRecordingRatePerHour(), 'f', 2)));
        ++rRow;
    }
    roomsTable_->setVisible(!roomsRepo.empty());
    roomsTitle_->setVisible(!roomsRepo.empty());

    engineersTable_->setRowCount(static_cast<int>(engineersRepo.size()));
    int eRow = 0;
    for (const SoundEngineer& eng : engineersRepo) {
        engineersTable_->setItem(eRow, 0, new QTableWidgetItem(QString::fromStdString(eng.getName())));
        engineersTable_->setItem(eRow, 1, new QTableWidgetItem(QString::fromStdString(eng.skillsLabel())));
        engineersTable_->setItem(eRow, 2, new QTableWidgetItem(QString::number(eng.hourlyCost(), 'f', 2)));
        ++eRow;
    }
    engineersTable_->setVisible(!engineersRepo.empty());
    engineersTitle_->setVisible(!engineersRepo.empty());

    populateCalculatorSelectors();
    recalculateCalculator();
}