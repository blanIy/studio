#include "ApproveDialog.h"

#include <memory>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QVBoxLayout>

#include "AppContext.h"
#include "BookingRequest.h"
#include "Equipment.h"
#include "Exceptions.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"

ApproveDialog::ApproveDialog(int requestId, AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QDialog(parent), requestId_(requestId), context_(context), themeManager_(themeManager) {
    setWindowTitle(QString::fromUtf8("Одобрение заявки #%1").arg(requestId_));
    setMinimumSize(500, 560);
    setModal(true);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(12);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(18, 18, 18, 18);
    cardLayout->setSpacing(12);
    rootLayout->addWidget(card, 1);

    summaryLabel_ = new QLabel(card);
    summaryLabel_->setWordWrap(true);
    cardLayout->addWidget(summaryLabel_);

    noAssignmentsLabel_ = new QLabel(card);
    noAssignmentsLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    noAssignmentsLabel_->setWordWrap(true);
    noAssignmentsLabel_->hide();
    cardLayout->addWidget(noAssignmentsLabel_);

    auto formLayoutOwner = std::make_unique<QFormLayout>();
    auto* formLayout = formLayoutOwner.get();
    formLayout->setSpacing(10);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    cardLayout->addLayout(formLayoutOwner.release());

    assignmentCombo_ = new QComboBox(card);
    assignmentCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Зал и инженер:"), assignmentCombo_);

    producerCombo_ = new QComboBox(card);
    producerCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Продюсер:"), producerCombo_);

    startEdit_ = new QDateTimeEdit(card);
    startEdit_->setCalendarPopup(true);
    startEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy HH:mm"));
    startEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Время начала:"), startEdit_);

    hoursSpin_ = new QDoubleSpinBox(card);
    hoursSpin_->setRange(Session::kMinHours, Session::kMaxHours);
    hoursSpin_->setSingleStep(0.5);
    hoursSpin_->setDecimals(1);
    hoursSpin_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Длительность, ч:"), hoursSpin_);

    auto* equipTitle = new QLabel(QString::fromUtf8("Аренда оборудования из зала:"), card);
    equipTitle->setProperty("role", QStringLiteral("caption"));
    cardLayout->addWidget(equipTitle);

    equipScrollArea_ = new QScrollArea(card);
    equipScrollArea_->setWidgetResizable(true);
    equipScrollArea_->setFrameShape(QFrame::NoFrame);
    equipScrollArea_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    equipContainer_ = new QWidget(equipScrollArea_);
    equipLayout_ = new QVBoxLayout(equipContainer_);
    equipLayout_->setContentsMargins(0, 0, 0, 0);
    equipLayout_->setSpacing(6);
    equipScrollArea_->setWidget(equipContainer_);
    cardLayout->addWidget(equipScrollArea_, 1);

    errorLabel_ = new QLabel(card);
    errorLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    errorLabel_->setWordWrap(true);
    errorLabel_->hide();
    cardLayout->addWidget(errorLabel_);

    auto btnRowOwner = std::make_unique<QHBoxLayout>();
    auto* btnRow = btnRowOwner.get();
    btnRow->setSpacing(10);
    btnRow->addStretch(1);

    cancelBtn_ = new QPushButton(QString::fromUtf8("Отмена"), this);
    cancelBtn_->setProperty("variant", QStringLiteral("secondary"));
    btnRow->addWidget(cancelBtn_);

    approveBtn_ = new QPushButton(QString::fromUtf8("Одобрить и создать сессию"), this);
    approveBtn_->setProperty("variant", QStringLiteral("primary"));
    approveBtn_->setDefault(true);
    btnRow->addWidget(approveBtn_);

    rootLayout->addLayout(btnRowOwner.release());

    populateProducers();
    loadAssignments();

    connect(assignmentCombo_, &QComboBox::currentIndexChanged, this, &ApproveDialog::onAssignmentChanged);
    connect(approveBtn_, &QPushButton::clicked, this, &ApproveDialog::onApproveClicked);
    connect(cancelBtn_, &QPushButton::clicked, this, &QDialog::reject);
}

void ApproveDialog::populateProducers() {
    producerCombo_->clear();
    producerCombo_->addItem(QString::fromUtf8("Без продюсера"), 0);
    for (const Producer& p : context_.studio().queries().producers()) {
        producerCombo_->addItem(QString::fromUtf8("%1 (%2/ч)")
            .arg(QString::fromStdString(p.getName()))
            .arg(p.hourlyCost(), 0, 'f', 2), p.getId());
    }
}

void ApproveDialog::loadAssignments() {
    const Studio& st = context_.studio();
    const BookingRequest& req = st.queries().requests().get(requestId_);

    const Client* client = st.queries().clients().find(req.getClientId());
    const Project* proj = req.getProjectId() != 0 ? st.queries().projects().find(req.getProjectId()) : nullptr;

    summaryLabel_->setText(QString::fromUtf8(
        "Заявка #%1 • Клиент: %2 • Тип: %3 (%4) • Проект: %5\n"
        "Желаемое начало: %6 • Длительность: %7 ч")
        .arg(req.getId())
        .arg(client ? QString::fromStdString(client->getName()) : QString::fromUtf8("Клиент #%1").arg(req.getClientId()))
        .arg(QString::fromUtf8(typeLabel(req.getType()).c_str()))
        .arg(req.getTypeParam())
        .arg(proj ? QString::fromStdString(proj->getTitle()) : QString::fromUtf8("Нет"))
        .arg(QString::fromUtf8(req.getDesiredStart().toString().c_str()))
        .arg(req.getHours(), 0, 'f', 1));

    startEdit_->setDateTime(AppContext::toQDateTime(req.getDesiredStart()));
    hoursSpin_->setValue(req.getHours());

    assignmentCombo_->clear();
    std::vector<Assignment> list;
    try {
        list = context_.bookings().availableAssignments(requestId_);
    }
    catch (const StudioException& e) {
        noAssignmentsLabel_->setText(QString::fromUtf8(e.what()));
        noAssignmentsLabel_->show();
        approveBtn_->setEnabled(false);
        return;
    }

    if (list.empty()) {
        noAssignmentsLabel_->setText(QString::fromUtf8(
            "Нет доступных комбинаций «зал + звукорежиссёр» для выбранного времени и параметров заявки. "
            "Проверьте занятость ресурсов, исправность критичного оборудования или измените время/длительность."));
        noAssignmentsLabel_->show();
        approveBtn_->setEnabled(false);
        return;
    }

    noAssignmentsLabel_->hide();
    approveBtn_->setEnabled(true);

    for (std::size_t i = 0; i < list.size(); ++i) {
        const StudioRoom* r = st.queries().rooms().find(list[i].roomId);
        const SoundEngineer* e = st.queries().engineers().find(list[i].engineerId);
        const QString rName = r ? QString::fromStdString(r->getName()) : QString::fromUtf8("Зал #%1").arg(list[i].roomId);
        const QString eName = e ? QString::fromStdString(e->getName()) : QString::fromUtf8("Инженер #%1").arg(list[i].engineerId);
        assignmentCombo_->addItem(QString::fromUtf8("%1 — %2").arg(rName, eName), static_cast<int>(i));
    }

    onAssignmentChanged(0);
}

void ApproveDialog::rebuildEquipmentForRoom(int roomId) {
    while (std::unique_ptr<QLayoutItem> item{equipLayout_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }
    for (QCheckBox* cb : equipCheckboxes_) {
        cb->hide();
        cb->deleteLater();
    }
    equipCheckboxes_.clear();

    const Studio& st = context_.studio();
    const StudioRoom* room = st.queries().rooms().find(roomId);
    if (!room || room->equipmentIds().empty()) {
        auto* emptyLbl = new QLabel(QString::fromUtf8("В выбранном зале нет установленного оборудования."), equipContainer_);
        emptyLbl->setProperty("role", QStringLiteral("caption"));
        equipLayout_->addWidget(emptyLbl);
        equipLayout_->addStretch(1);
        return;
    }

    for (int eqId : room->equipmentIds()) {
        const Equipment* eq = st.queries().equipment().find(eqId);
        if (!eq) continue;
        const QString statusStr = eq->isWorking()
            ? QString::fromUtf8("исправно")
            : QString::fromUtf8("неисправно");
        auto* cb = new QCheckBox(QString::fromUtf8("%1 (%2, аренда: %3, %4)")
            .arg(QString::fromStdString(eq->getModel()))
            .arg(QString::fromUtf8(typeLabel(eq->getType()).c_str()))
            .arg(eq->getRentalFee(), 0, 'f', 2)
            .arg(statusStr), equipContainer_);
        cb->setProperty("eqId", eq->getId());
        cb->setEnabled(eq->isWorking());
        equipLayout_->addWidget(cb);
        equipCheckboxes_.push_back(cb);
    }
    equipLayout_->addStretch(1);
}

void ApproveDialog::onAssignmentChanged(int) {
    std::vector<Assignment> list;
    try {
        list = context_.bookings().availableAssignments(requestId_);
    }
    catch (const StudioException&) {
        return;
    }

    const int idx = assignmentCombo_->currentData().isValid() ? assignmentCombo_->currentData().toInt() : -1;
    if (idx < 0 || static_cast<std::size_t>(idx) >= list.size()) {
        rebuildEquipmentForRoom(0);
        return;
    }
    rebuildEquipmentForRoom(list[static_cast<std::size_t>(idx)].roomId);
}

void ApproveDialog::onApproveClicked() {
    errorLabel_->hide();

    std::vector<Assignment> list;
    try {
        list = context_.bookings().availableAssignments(requestId_);
    }
    catch (const StudioException& e) {
        QMessageBox::warning(this, QString::fromUtf8("Ошибка одобрения"), QString::fromUtf8(e.what()));
        return;
    }

    const int idx = assignmentCombo_->currentData().isValid() ? assignmentCombo_->currentData().toInt() : -1;
    if (idx < 0 || static_cast<std::size_t>(idx) >= list.size()) {
        QMessageBox::warning(this, QString::fromUtf8("Ошибка одобрения"),
            QString::fromUtf8("Выберите доступную пару «зал и звукорежиссёр»."));
        return;
    }

    const Assignment chosen = list[static_cast<std::size_t>(idx)];
    ApprovalData approval;
    approval.roomId = chosen.roomId;
    approval.engineerId = chosen.engineerId;
    approval.producerId = producerCombo_->currentData().isValid() ? producerCombo_->currentData().toInt() : 0;
    approval.start = AppContext::toCoreDateTime(startEdit_->dateTime());
    approval.hours = hoursSpin_->value();

    for (const QCheckBox* cb : equipCheckboxes_) {
        if (cb->isChecked()) {
            approval.rentedEquipmentIds.push_back(cb->property("eqId").toInt());
        }
    }

    try {
        createdSessionId_ = context_.bookings().approve(requestId_, approval, context_.now());
        context_.save();
        accept();
    }
    catch (const StudioException& e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
        errorLabel_->style()->unpolish(errorLabel_);
        errorLabel_->style()->polish(errorLabel_);
        errorLabel_->show();
        QMessageBox::warning(this, QString::fromUtf8("Не удалось одобрить заявку"), QString::fromUtf8(e.what()));
    }
}