#include "RegisterDialog.h"

#include <memory>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "Exceptions.h"
#include "PasswordField.h"
#include "PasswordPolicy.h"
#include "Person.h"
#include "ThemeManager.h"

RegisterDialog::RegisterDialog(AppContext& context,
    ThemeManager& themeManager,
    bool bootstrapMode,
    QWidget* parent)
    : QDialog(parent),
    context_(context),
    themeManager_(themeManager),
    bootstrapMode_(bootstrapMode) {
    const QString studioName = QString::fromUtf8(branding::kStudioName.data(),
        static_cast<int>(branding::kStudioName.size()));
    setWindowTitle(bootstrapMode_
        ? QString::fromUtf8("Создание первого администратора — %1").arg(studioName)
        : QString::fromUtf8("Регистрация клиента — %1").arg(studioName));
    setMinimumSize(480, 480);
    setModal(true);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(12);

    auto* card = new QFrame(container);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    mainLayout->addWidget(card);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 20, 20, 20);
    cardLayout->setSpacing(12);

    auto* headerLabel = new QLabel(
        bootstrapMode_
        ? QString::fromUtf8("Первый запуск: создание администратора")
        : QString::fromUtf8("Регистрация нового клиента"),
        card);
    headerLabel->setProperty("role", QStringLiteral("h2"));
    headerLabel->setWordWrap(true);
    cardLayout->addWidget(headerLabel);

    auto* subLabel = new QLabel(
        bootstrapMode_
        ? QString::fromUtf8("Задайте учётные данные администратора студии %1").arg(studioName)
        : QString::fromUtf8("Заполните контактные данные и выберите логин и пароль"),
        card);
    subLabel->setProperty("role", QStringLiteral("caption"));
    subLabel->setWordWrap(true);
    cardLayout->addWidget(subLabel);

    auto formLayoutOwner = std::make_unique<QFormLayout>();
    auto* formLayout = formLayoutOwner.get();
    formLayout->setSpacing(10);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    cardLayout->addLayout(formLayoutOwner.release());

    if (!bootstrapMode_) {
        nameEdit_ = new QLineEdit(card);
        nameEdit_->setPlaceholderText(QString::fromUtf8("Иван Иванов"));
        nameEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        formLayout->addRow(QString::fromUtf8("ФИО:"), nameEdit_);

        emailEdit_ = new QLineEdit(card);
        emailEdit_->setPlaceholderText(QString::fromUtf8("user@example.com"));
        emailEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        formLayout->addRow(QString::fromUtf8("Email:"), emailEdit_);

        phoneEdit_ = new QLineEdit(card);
        phoneEdit_->setPlaceholderText(QString::fromUtf8("+375291234567"));
        phoneEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        formLayout->addRow(QString::fromUtf8("Телефон:"), phoneEdit_);

        bandEdit_ = new QLineEdit(card);
        bandEdit_->setPlaceholderText(QString::fromUtf8("Название группы или псевдоним"));
        bandEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        formLayout->addRow(QString::fromUtf8("Группа / артист:"), bandEdit_);
    }

    loginEdit_ = new QLineEdit(card);
    loginEdit_->setPlaceholderText(QString::fromUtf8("4–20 символов: латиница, цифры, _"));
    loginEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Логин:"), loginEdit_);

    passwordEdit_ = new PasswordField(themeManager_, card);
    passwordEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Пароль:"), passwordEdit_);

    confirmEdit_ = new PasswordField(themeManager_, card);
    confirmEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Подтверждение:"), confirmEdit_);

    auto rulesLayoutOwner = std::make_unique<QVBoxLayout>();
    rulesLayout_ = rulesLayoutOwner.get();
    rulesLayout_->setContentsMargins(0, 0, 0, 0);
    rulesLayout_->setSpacing(4);
    cardLayout->addLayout(rulesLayoutOwner.release());

    strengthLabel_ = new QLabel(card);
    strengthLabel_->setWordWrap(true);
    rulesLayout_->addWidget(strengthLabel_);

    errorLabel_ = new QLabel(card);
    errorLabel_->setWordWrap(true);
    errorLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    errorLabel_->hide();
    cardLayout->addWidget(errorLabel_);

    auto btnLayoutOwner = std::make_unique<QHBoxLayout>();
    auto* btnLayout = btnLayoutOwner.get();
    btnLayout->setSpacing(12);
    btnLayout->addStretch(1);

    cancelBtn_ = new QPushButton(QString::fromUtf8("Отмена"), card);
    cancelBtn_->setProperty("variant", QStringLiteral("ghost"));
    btnLayout->addWidget(cancelBtn_);

    submitBtn_ = new QPushButton(
        bootstrapMode_ ? QString::fromUtf8("Создать администратора")
        : QString::fromUtf8("Зарегистрироваться"),
        card);
    submitBtn_->setDefault(true);
    submitBtn_->setProperty("variant", QStringLiteral("primary"));
    btnLayout->addWidget(submitBtn_);

    cardLayout->addLayout(btnLayoutOwner.release());

    mainLayout->addStretch(1);

    connect(submitBtn_, &QPushButton::clicked, this, &RegisterDialog::onSubmitClicked);
    connect(cancelBtn_, &QPushButton::clicked, this, &QDialog::reject);
    connect(loginEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);
    connect(passwordEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);
    connect(confirmEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);

    updatePasswordHints();
}

void RegisterDialog::setRuleLabelState(QLabel* label, const QString& text, bool ok) {
    label->setText(text);
    label->setProperty("state", ok ? QStringLiteral("ok") : QStringLiteral("todo"));
    label->style()->unpolish(label);
    label->style()->polish(label);
}

void RegisterDialog::clearRuleLabels() {
    for (QLabel* lbl : ruleLabels_) {
        rulesLayout_->removeWidget(lbl);
        lbl->hide();
        lbl->deleteLater();
    }
    ruleLabels_.clear();
}

void RegisterDialog::updatePasswordHints() {
    const std::string login = loginEdit_->text().trimmed().toStdString();
    const std::string pass = passwordEdit_->text().toStdString();
    const std::string confirm = confirmEdit_->text().toStdString();

    const int score = PasswordPolicy::strengthScore(pass);
    const auto violations = PasswordPolicy::validatePassword(login, pass, confirm);

    setRuleLabelState(strengthLabel_,
        QString::fromUtf8("Надёжность пароля: %1/4").arg(score),
        score >= 3);

    clearRuleLabels();

    QWidget* parentCard = strengthLabel_->parentWidget();
    if (violations.empty()) {
        auto* okLabel = new QLabel(parentCard);
        okLabel->setWordWrap(true);
        setRuleLabelState(okLabel, QString::fromUtf8("✓ Все требования к паролю выполнены"), true);
        rulesLayout_->addWidget(okLabel);
        ruleLabels_.push_back(okLabel);
    }
    else {
        for (const auto& v : violations) {
            auto* itemLabel = new QLabel(parentCard);
            itemLabel->setWordWrap(true);
            setRuleLabelState(itemLabel, QString::fromUtf8("• %1").arg(QString::fromUtf8(v.c_str())), false);
            rulesLayout_->addWidget(itemLabel);
            ruleLabels_.push_back(itemLabel);
        }
    }
}

void RegisterDialog::onSubmitClicked() {
    errorLabel_->hide();

    const QString loginQ = loginEdit_->text().trimmed();
    const std::string login = loginQ.toStdString();
    const std::string pass = passwordEdit_->text().toStdString();
    const std::string confirm = confirmEdit_->text().toStdString();

    try {
        if (bootstrapMode_) {
            context_.auth().bootstrapAdmin(login, pass, confirm);
        }
        else {
            Client cl(0,
                nameEdit_->text().trimmed().toStdString(),
                phoneEdit_->text().trimmed().toStdString(),
                emailEdit_->text().trimmed().toStdString(),
                bandEdit_->text().trimmed().toStdString(),
                0.0);
            context_.auth().registerClientAccount(login, pass, confirm, std::move(cl));
        }
    }
    catch (const WeakPasswordException& e) {
        QString msg = QString::fromUtf8("Пароль не соответствует требованиям:");
        for (const auto& v : e.violations()) {
            msg += QString::fromUtf8("\n• ") + QString::fromUtf8(v.c_str());
        }
        errorLabel_->setText(msg);
        errorLabel_->show();
        return;
    }
    catch (const StudioException& e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
        errorLabel_->show();
        return;
    }
    catch (const std::exception& e) {
        QMessageBox::critical(this, QString::fromUtf8("Ошибка"), QString::fromUtf8(e.what()));
        return;
    }

    try {
        context_.save();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(
            this,
            QString::fromUtf8("Предупреждение"),
            QString::fromUtf8("Учётная запись создана, но данные не удалось записать на диск: %1. Они будут сохранены при выходе из программы")
            .arg(QString::fromUtf8(e.what())));
    }
    catch (const std::exception& e) {
        QMessageBox::warning(
            this,
            QString::fromUtf8("Предупреждение"),
            QString::fromUtf8("Учётная запись создана, но данные не удалось записать на диск: %1. Они будут сохранены при выходе из программы")
            .arg(QString::fromUtf8(e.what())));
    }

    createdLogin_ = loginQ;
    accept();
}