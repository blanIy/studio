#include "BookingFormDialog.h"

#include <memory>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStyle>
#include <QTextEdit>
#include <QVBoxLayout>

#include "AppContext.h"
#include "BookingRequest.h"
#include "Exceptions.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "ThemeManager.h"
#include "User.h"
#include "Utils.h"

namespace {

    QString paramCaptionForType(SessionType t) {
        switch (t) {
            using enum SessionType;
        case RECORDING:
            return QString::fromUtf8("Количество треков:");
        case MIXING:
            return QString::fromUtf8("Количество стемов:");
        case MASTERING:
            return QString::fromUtf8("Количество форматов выдачи:");
        case REHEARSAL:
        default:
            return QString::fromUtf8("Количество музыкантов:");
        }
    }

}

BookingFormDialog::BookingFormDialog(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QDialog(parent), context_(context), themeManager_(themeManager) {
    setWindowTitle(QString::fromUtf8("Новая заявка на бронирование"));
    setMinimumSize(480, 560);
    setModal(true);

    const User* u = context_.auth().currentUser();
    isAdmin_ = (u && u->getRole() == Role::ADMIN);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(12);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea, 1);

    auto* scrollContent = new QWidget(scrollArea);
    scrollContent->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrollArea->setWidget(scrollContent);

    auto* contentLayout = new QVBoxLayout(scrollContent);
    contentLayout->setContentsMargins(4, 4, 4, 4);
    contentLayout->setSpacing(12);

    auto* formCard = new QFrame(scrollContent);
    formCard->setObjectName(QStringLiteral("CardFrame"));
    formCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* cardLayout = new QVBoxLayout(formCard);
    cardLayout->setContentsMargins(18, 18, 18, 18);
    cardLayout->setSpacing(12);
    contentLayout->addWidget(formCard);

    auto formLayoutOwner = std::make_unique<QFormLayout>();
    auto* formLayout = formLayoutOwner.get();
    formLayout->setSpacing(10);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    cardLayout->addLayout(formLayoutOwner.release());

    clientRowLabel_ = new QLabel(QString::fromUtf8("Клиент:"), formCard);
    clientCombo_ = new QComboBox(formCard);
    clientCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(clientRowLabel_, clientCombo_);
    clientRowLabel_->setVisible(isAdmin_);
    clientCombo_->setVisible(isAdmin_);

    typeCombo_ = new QComboBox(formCard);
    typeCombo_->addItem(QString::fromUtf8("Запись (K = 1.00)"), static_cast<int>(SessionType::RECORDING));
    typeCombo_->addItem(QString::fromUtf8("Сведение (K = 1.15)"), static_cast<int>(SessionType::MIXING));
    typeCombo_->addItem(QString::fromUtf8("Мастеринг (K = 1.30)"), static_cast<int>(SessionType::MASTERING));
    typeCombo_->addItem(QString::fromUtf8("Репетиция (K = 0.85)"), static_cast<int>(SessionType::REHEARSAL));
    typeCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Тип сессии:"), typeCombo_);

    projectCombo_ = new QComboBox(formCard);
    projectCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Проект:"), projectCombo_);

    paramLabel_ = new QLabel(paramCaptionForType(SessionType::RECORDING), formCard);
    paramSpin_ = new QSpinBox(formCard);
    paramSpin_->setRange(1, 200);
    paramSpin_->setValue(4);
    paramSpin_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(paramLabel_, paramSpin_);

    startEdit_ = new QDateTimeEdit(formCard);
    startEdit_->setCalendarPopup(true);
    startEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy HH:mm"));
    startEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    const QDateTime defaultStart = AppContext::toQDateTime(context_.now()).addDays(1);
    startEdit_->setDateTime(QDateTime(defaultStart.date(), QTime(10, 0)));
    formLayout->addRow(QString::fromUtf8("Дата и время начала:"), startEdit_);

    hoursSpin_ = new QDoubleSpinBox(formCard);
    hoursSpin_->setRange(Session::kMinHours, Session::kMaxHours);
    hoursSpin_->setSingleStep(0.5);
    hoursSpin_->setDecimals(1);
    hoursSpin_->setValue(2.0);
    hoursSpin_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Длительность, ч:"), hoursSpin_);

    roomCombo_ = new QComboBox(formCard);
    roomCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Предпочтительный зал:"), roomCombo_);

    engineerCombo_ = new QComboBox(formCard);
    engineerCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Предпочтительный инженер:"), engineerCombo_);

    commentEdit_ = new QTextEdit(formCard);
    commentEdit_->setAcceptRichText(false);
    commentEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Комментарий:"), commentEdit_);

    counterLabel_ = new QLabel(QString::fromUtf8("0 / %1 символов").arg(BookingRequest::kMaxCommentLength), formCard);
    counterLabel_->setProperty("role", QStringLiteral("caption"));
    counterLabel_->setAlignment(Qt::AlignRight);
    cardLayout->addWidget(counterLabel_);

    auto* estimateCard = new QFrame(scrollContent);
    estimateCard->setObjectName(QStringLiteral("CardFrame"));
    estimateCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* estLayout = new QVBoxLayout(estimateCard);
    estLayout->setContentsMargins(18, 14, 18, 14);
    estLayout->setSpacing(4);

    feedback_.estimateValueLabel_ = new QLabel(estimateCard);
    feedback_.estimateValueLabel_->setProperty("role", QStringLiteral("h2"));
    estLayout->addWidget(feedback_.estimateValueLabel_);

    feedback_.estimateNoteLabel_ = new QLabel(estimateCard);
    feedback_.estimateNoteLabel_->setProperty("role", QStringLiteral("caption"));
    feedback_.estimateNoteLabel_->setWordWrap(true);
    estLayout->addWidget(feedback_.estimateNoteLabel_);

    contentLayout->addWidget(estimateCard);

    feedback_.errorLabel_ = new QLabel(scrollContent);
    feedback_.errorLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    feedback_.errorLabel_->setWordWrap(true);
    feedback_.errorLabel_->hide();
    contentLayout->addWidget(feedback_.errorLabel_);

    contentLayout->addStretch(1);

    auto btnRowOwner = std::make_unique<QHBoxLayout>();
    auto* btnRow = btnRowOwner.get();
    btnRow->setSpacing(10);
    btnRow->addStretch(1);

    cancelBtn_ = new QPushButton(QString::fromUtf8("Отмена"), this);
    cancelBtn_->setProperty("variant", QStringLiteral("secondary"));
    btnRow->addWidget(cancelBtn_);

    submitBtn_ = new QPushButton(QString::fromUtf8("Подать заявку"), this);
    submitBtn_->setProperty("variant", QStringLiteral("primary"));
    submitBtn_->setDefault(true);
    btnRow->addWidget(submitBtn_);

    rootLayout->addLayout(btnRowOwner.release());

    populateClients();
    populatePreferences();

    const int initialClientId = clientCombo_->currentData().isValid() ? clientCombo_->currentData().toInt() : 0;
    populateProjectsForClient(initialClientId);

    connect(clientCombo_, &QComboBox::currentIndexChanged, this, &BookingFormDialog::onClientChanged);
    connect(typeCombo_, &QComboBox::currentIndexChanged, this, &BookingFormDialog::onTypeChanged);
    connect(projectCombo_, &QComboBox::currentIndexChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(paramSpin_, &QSpinBox::valueChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(startEdit_, &QDateTimeEdit::dateTimeChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(hoursSpin_, &QDoubleSpinBox::valueChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(roomCombo_, &QComboBox::currentIndexChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(engineerCombo_, &QComboBox::currentIndexChanged, this, &BookingFormDialog::recalculateEstimate);
    connect(commentEdit_, &QTextEdit::textChanged, this, &BookingFormDialog::onCommentChanged);
    connect(submitBtn_, &QPushButton::clicked, this, &BookingFormDialog::onSubmitClicked);
    connect(cancelBtn_, &QPushButton::clicked, this, &QDialog::reject);

    recalculateEstimate();
}

void BookingFormDialog::populateClients() {
    clientCombo_->clear();
    const User* u = context_.auth().currentUser();
    if (!u) return;

    if (u->getRole() == Role::CLIENT) {
        const int cid = u->getLinkedPersonId();
        const Client* c = context_.studio().queries().clients().find(cid);
        const QString label = c ? QString::fromStdString(c->getName())
            : QString::fromUtf8("Клиент #%1").arg(cid);
        clientCombo_->addItem(label, cid);
    }
    else {
        for (const Client& c : context_.studio().queries().clients()) {
            clientCombo_->addItem(QString::fromUtf8("%1 (#%2)")
                .arg(QString::fromStdString(c.getName()))
                .arg(c.getId()), c.getId());
        }
    }
}

void BookingFormDialog::populateProjectsForClient(int clientId) {
    projectCombo_->clear();
    projectCombo_->addItem(QString::fromUtf8("Не выбран"), 0);
    if (clientId == 0) return;

    const auto projs = context_.studio().queries().projectsOfClient(clientId);
    for (const Project* p : projs) {
        projectCombo_->addItem(QString::fromUtf8("%1 (%2)")
            .arg(QString::fromStdString(p->getTitle()))
            .arg(QString::fromUtf8(statusLabel(p->getStatus()).c_str())), p->getId());
    }
}

void BookingFormDialog::populatePreferences() {
    roomCombo_->clear();
    roomCombo_->addItem(QString::fromUtf8("Любой зал"), 0);
    for (const StudioRoom& r : context_.studio().queries().rooms()) {
        roomCombo_->addItem(QString::fromUtf8("%1 (%2/ч)")
            .arg(QString::fromStdString(r.getName()))
            .arg(r.getRecordingRatePerHour(), 0, 'f', 2), r.getId());
    }

    engineerCombo_->clear();
    engineerCombo_->addItem(QString::fromUtf8("Любой звукорежиссёр"), 0);
    for (const SoundEngineer& e : context_.studio().queries().engineers()) {
        engineerCombo_->addItem(QString::fromUtf8("%1 (%2/ч)")
            .arg(QString::fromStdString(e.getName()))
            .arg(e.hourlyCost(), 0, 'f', 2), e.getId());
    }
}

void BookingFormDialog::onClientChanged(int) {
    const int cid = clientCombo_->currentData().isValid() ? clientCombo_->currentData().toInt() : 0;
    populateProjectsForClient(cid);
    recalculateEstimate();
}

void BookingFormDialog::onTypeChanged(int) {
    const auto t = static_cast<SessionType>(typeCombo_->currentData().toInt());
    paramLabel_->setText(paramCaptionForType(t));
    recalculateEstimate();
}

void BookingFormDialog::onCommentChanged() {
    const std::string utf8Text = commentEdit_->toPlainText().toStdString();
    const std::size_t len = util::utf8Length(utf8Text);
    counterLabel_->setText(QString::fromUtf8("%1 / %2 символов")
        .arg(len)
        .arg(BookingRequest::kMaxCommentLength));
    if (len > BookingRequest::kMaxCommentLength) {
        setFieldError(QString::fromUtf8("Превышена максимальная длина комментария (%1 символов).")
            .arg(BookingRequest::kMaxCommentLength));
    }
    else {
        clearFieldError();
    }
}

void BookingFormDialog::setFieldError(const QString& text) {
    feedback_.errorLabel_->setText(text);
    feedback_.errorLabel_->style()->unpolish(feedback_.errorLabel_);
    feedback_.errorLabel_->style()->polish(feedback_.errorLabel_);
    feedback_.errorLabel_->show();
}

void BookingFormDialog::clearFieldError() {
    feedback_.errorLabel_->clear();
    feedback_.errorLabel_->hide();
}

void BookingFormDialog::recalculateEstimate() {
    const Studio& st = context_.studio();
    const auto t = static_cast<SessionType>(typeCombo_->currentData().toInt());
    const int typeParam = paramSpin_->value();
    const double hours = hoursSpin_->value();
    const int clientId = clientCombo_->currentData().isValid() ? clientCombo_->currentData().toInt() : 0;

    int roomId = roomCombo_->currentData().isValid() ? roomCombo_->currentData().toInt() : 0;
    bool roomAssumed = false;
    if (roomId == 0 && !st.queries().rooms().empty()) {
        roomId = st.queries().rooms().begin()->getId();
        roomAssumed = true;
    }

    int engId = engineerCombo_->currentData().isValid() ? engineerCombo_->currentData().toInt() : 0;
    bool engAssumed = false;
    if (engId == 0 && !st.queries().engineers().empty()) {
        engId = st.queries().engineers().begin()->getId();
        engAssumed = true;
    }

    if (roomId == 0 || engId == 0) {
        feedback_.estimateValueLabel_->setText(QString::fromUtf8("Оценка недоступна"));
        feedback_.estimateNoteLabel_->setText(QString::fromUtf8("В студии должны быть добавлены хотя бы один зал и звукорежиссёр."));
        return;
    }

    try {
        const double amount = st.schedule().estimateCost(t, typeParam, hours, CostParticipants{roomId, engId, clientId, 0}, {});
        feedback_.estimateValueLabel_->setText(QString::fromUtf8("Ориентировочно: %1")
            .arg(QString::fromStdString(util::formatMoney(amount))));

        QString note;
        if (roomAssumed || engAssumed) {
            note = QString::fromUtf8("Расчёт выполнен по базовому доступному залу/инженеру (без учёта аренды оборудования и продюсера).");
        }
        else {
            note = QString::fromUtf8("Без учёта дополнительной аренды оборудования и услуг продюсера.");
        }
        feedback_.estimateNoteLabel_->setText(note);
    }
    catch (const StudioException& e) {
        feedback_.estimateValueLabel_->setText(QString::fromUtf8("Оценка недоступна"));
        feedback_.estimateNoteLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void BookingFormDialog::onSubmitClicked() {
    clearFieldError();

    const int clientId = clientCombo_->currentData().isValid() ? clientCombo_->currentData().toInt() : 0;
    if (clientId == 0) {
        setFieldError(QString::fromUtf8("Выберите клиента для заявки."));
        return;
    }

    RequestData data;
    data.clientId = clientId;
    data.projectId = projectCombo_->currentData().isValid() ? projectCombo_->currentData().toInt() : 0;
    data.type = static_cast<SessionType>(typeCombo_->currentData().toInt());
    data.typeParam = paramSpin_->value();
    data.desiredStart = AppContext::toCoreDateTime(startEdit_->dateTime());
    data.hours = hoursSpin_->value();
    data.preferredRoomId = roomCombo_->currentData().isValid() ? roomCombo_->currentData().toInt() : 0;
    data.preferredEngineerId = engineerCombo_->currentData().isValid() ? engineerCombo_->currentData().toInt() : 0;
    data.comment = commentEdit_->toPlainText().toStdString();

    try {
        createdRequestId_ = context_.bookings().submit(std::move(data), context_.now());
        context_.save();
        accept();
    }
    catch (const StudioException& e) {
        setFieldError(QString::fromUtf8(e.what()));
    }
}